# Architecture Overview — stream-heavy-hitters

**Status:** agreed design for implementation; no implementation is claimed by this document.  
**Language:** C++20; GCC/Clang on Linux.  
**Goal:** a reusable streaming frequency estimator and approximate Top-K candidate tracker for string keys.

## 1. Scope and rationale
Inputs are events identified by byte strings, e.g. `192.168.1.10`, `#sarajevo`, `news_42`, `song_27`, or `category:sport`. A data-source adapter decides what constitutes a counted event; the library never needs to know whether a key represents a person, news item, IP address, or category.

The two questions are different:
- **Frequency query:** "How often has this *specified* key occurred?" -> Count-Min Sketch (CMS).
- **Heavy-hitter discovery:** "Which keys seem to be most frequent?" -> bounded candidate set with an indexed min-heap, ranked using CMS frequency estimates.

This is an **approximate discovery system**. A CMS on its own does not enumerate original keys, while the bounded candidate tracker can miss true top items. The goal is correctness of the implementation **and honest characterization of its approximation limits**, not proof that it is always faster or more accurate than an exact hash map.

## 2. Data flow
```text
UTF-8 / byte-string events (plain text file or app adapter)
                   |
                   v
        HeavyHittersTracker::update(key)
                   |
                   v
        CountMinSketch::update(key)
                   |
                   v
        Per-row universal string hashing
                   |
                   v
            d x w counter matrix
                   |
                   v
        CountMinSketch::estimate(key)
                   |
                   v
        Bounded candidate tracker
         indexed min-heap + key/index map
                   |
                   v
  topK(): re-estimate stored candidates, sort, return
                   |
                   v
         Console and optional CSV output
```

## 3. Concrete universal hashing scheme

### 3.1 Domain and representation
- Treat `std::string` as a byte sequence of length `L`, not as Unicode characters.
- Default max length: `B = 1024` bytes; reject longer strings with a clear error. Configure a different `B` if needed.
- Byte values use `static_cast<unsigned char>(key[i])`, ensuring correct 0..255 interpretation regardless of `char` signedness.
- Keys are case sensitive, including punctuation; text normalization/canonicalization belongs to the adapter.

### 3.2 Pairwise-independent hash to a prime field
Let `p = 2^61 - 1` (prime). For **each row** `r` choose independently and uniformly:
- bias `b_r` in `F_p`;
- length coefficient `lambda_r` in `F_p`;
- position coefficients `a_{r,0}, ..., a_{r,B-1}` in `F_p`.

For a byte string `s` of length `L <= B`:

```text
H_r(s) = [ b_r + lambda_r * L
             + sum_{i=0}^{L-1}(a_{r,i} * unsigned_byte(s[i])) ] mod p
h_r(s) = H_r(s) mod w
```

For distinct supported strings `s != t`, their vectors `(length, byte_0, ..., byte_{B-1})` are distinct over `F_p` (pad unfilled positions with zero). With independent uniform coefficients and a random bias, `H_r(s)` and `H_r(t)` are pairwise independent and uniform in `F_p`. This is **direct universal hashing of byte strings**; there is no preliminary `std::hash` or lossy 64-bit fingerprint.

**Subtlety:** because `p` may not be divisible by `w`, reducing a uniform field element via `% w` has a tiny bias. A safe collision bound after reduction is `Pr[h_r(s)=h_r(t)] <= ceil(p/w)/p <= 1/w + 1/p`, rather than asserting equality to `1/w`. The CMS textbook `w = ceil(e/epsilon)` dimension formula is a nominal choice under the idealized universal-bucket assumption; document this slight finite-field correction honestly. `w` is the number of columns and **need not be prime**; `p` is prime.

Implementation: use unsigned 128-bit intermediates for products; reduce modulo `p` at each step to prevent overflow. Seed `std::mt19937_64` once in the constructor and sample parameters uniformly with `std::uniform_int_distribution<uint64_t>(0, p-1)`. Never reseed per key. Exact bit-for-bit behavior across different standard-library implementations is not guaranteed by `uniform_int_distribution`; tests should fix one toolchain or use a specified sampler if cross-platform bitwise reproducibility is later required.

### 3.3 Cost
For key length `L`, one row costs `O(L)` arithmetic and all rows `O(dL)`; the counters require `8*d*w` bytes, and random hash coefficients take about `8*d*(B+2)` bytes. This is fixed with respect to the **number of distinct observed keys**, but is not independent of configured maximum key length.

## 4. Count-Min Sketch

Memory: flat `std::vector<uint64_t> counters` of length `d*w`, accessed as `counters[r*w + h_r(s)]`.

```text
update(s):
  validate s length and available counter capacity
  compute all row indices h_r(s)
  for r in 0 .. d-1: counters[r, index[r]] += 1
  totalEvents += 1

estimate(s):
  compute row indices h_r(s)
  return min_{r=0..d-1} counters[r, index[r]]
```

For insert-only streams, `estimate(s) >= actual_frequency(s)`; collisions can increase the estimate. **Events total** `T` and **distinct keys** `N` are separate quantities: `T` appears in the theoretical error scale, while exact hash-map memory is `O(N)`.

Config:
- Either `(w, d)` or `(epsilon, delta)`.
- Standard nominal dimensions: `w = ceil(e / epsilon)`, `d = ceil(ln(1 / delta))`, with `0 < epsilon`, `0 < delta < 1`, and a configured memory limit.
- Check for invalid, infeasible, or overflowing dimensions before allocation.
- Important: applying standard `epsilon,delta` probability claims to `%w` requires accounting for its small bias; exact textbook bounds are stated for the ideal hashing assumptions, and should not be overclaimed.

## 5. Top-K candidate tracking: indexed min-heap

Use a custom binary min-heap (array of candidates) plus a bounded `unordered_map<string, heap_index>`. The map stores **only current candidates**, at most `M`, and is not a global map of all distinct input keys.

Candidate state: `{key, cachedEstimate}`. `M >= K >= 1`, default suggested `M = 4*K`. Keep original strings to return human-readable results.

```text
onUpdate(s):
  cms.update(s)
  f = cms.estimate(s)
  if s is already a candidate:
      replace its cachedEstimate with f
      repair heap position (index map updated on swaps)
  else if heap size < M:
      add (s, f); sift-up
  else if f > heap.min.cachedEstimate:
      remove heap root candidate from index map
      replace root with (s, f); update map; sift-down
  else:
      do nothing

topK():
  for all stored candidate strings, recompute cms.estimate(key)
  sort by estimated frequency descending, then key ascending
  return first K
```

The min-heap orders candidates by their **cached estimates at their last own arrival**. Other updates can raise a candidate's current CMS estimate through collisions, leaving the cache stale. This is a deliberate, documented heuristic; avoid describing the heap root as the exact least-frequent element. Query-time recomputation re-ranks **stored** candidates only; it cannot recover an evicted key.

Heap invariants:
- root has lowest cached estimate, with a stable deterministic tie rule;
- every heap entry has exactly one matching key/index map entry;
- size never exceeds `M`;
- no duplicate keys;
- after changing an entry, repair heap in `O(log M)` and update all moved indices.

Expected map access is `O(1)`; one event needs `O(d*L + log M)` work for accepted or updated candidates. `topK()` costs roughly `O(M*d*B + M log M)`, not `O(K)`.

**No Space-Saving claim:** this candidate admission policy is *not* the Space-Saving replacement rule (`min+1`). We may implement Space-Saving later for comparison, but not in the initial scope.

## 6. Proposed C++ interfaces (illustrative, refine with tests)
```cpp
struct CmsConfig {
    std::size_t width;
    std::size_t depth;
    std::size_t maxKeyBytes = 1024;
    std::uint64_t seed = 42;
};

class CountMinSketch {
public:
    explicit CountMinSketch(const CmsConfig& config);
    void update(const std::string& key);
    [[nodiscard]] std::uint64_t estimate(const std::string& key) const;
    [[nodiscard]] std::uint64_t totalEvents() const noexcept;
};

struct RankedKey {
    std::string key;
    std::uint64_t estimatedCount;
};

class HeavyHittersTracker {
public:
    HeavyHittersTracker(CmsConfig config, std::size_t k,
                        std::size_t candidateCapacity);
    void update(const std::string& key);
    [[nodiscard]] std::uint64_t estimate(const std::string& key) const;
    [[nodiscard]] std::vector<RankedKey> topK() const;
};
```

`epsilon/delta` factory/config constructor can be added without compromising the direct `(w,d)` interface. The API is intentionally small and suitable for unit tests.

## 7. Input and output
- First CLI version accepts one key per line as an event, e.g. `examples/news.txt` or `examples/ip_addresses.txt`.
- CLI flags should include `--input`, `--k`, `--candidates`, `--width`/`--depth` (or `--epsilon`/`--delta`), `--seed`, `--output-csv`.
- Empty input is valid; define a documented policy for blank lines (e.g. skip blank records at the CLI layer), while the core library should support empty-string keys.
- Output top candidates with CMS estimated counts. Describe results as estimates; no unverified security or recommendation inference.
- Later, a separate CSV reader can extract an ID column. This is an **adapter**; it does not change library code.

## 8. Tests and acceptance criteria
1. Hashing: same key/seed/config -> same row indices; all indices in `[0,w)`; correct handling of length, punctuation, NUL, UTF-8 bytes, maximal length, and invalid length.
2. CMS: hand-verifiable counters and estimates; no underestimation on insert-only test streams; collision-induced overestimation; reproducibility; no overflow or partial mutation on rejected inputs.
3. Heap: invariant and map-index consistency after arbitrary updates and root replacement, including ties.
4. Tracker: never stores more than `M` keys; never duplicates keys; `topK()` ordered consistently; estimates equal direct CMS queries for returned keys; acknowledge approximate candidate recall.
5. Demonstration: same binary works on an IP-address stream and a news-ID stream, with no modifications to the library.
6. Evaluation: compare CMS results against exact offline `unordered_map` only for validation; show absolute error, a small Recall@K example, and at least one actual visualization.
7. Build: clean CMake/CTest run on selected Linux GCC/Clang configuration. Document sanitizer checks if performed.

## 9. Performance and memory accounting
- CMS counters: `O(dw)` (`8*d*w` bytes with `uint64_t`).
- Hash parameters: `O(dB)` (roughly `8*d*(B+2)` bytes).
- Candidate structures: `O(M*B)` worst-case string storage plus heap/index-map overhead.
- Total *configured* storage: `O(dw + dB + MB)`, independent of the number `N` of distinct observed keys, assuming configured finite `B`, `M`, `d`, `w`.
- One update on a key of length `L`: `O(dL + log M)` expected for the tracker (hashing dominates when strings are long); CMS-only update/query: `O(dL)`.

## 10. Non-goals and cautions
- No guarantee that approximate Top-K contains the true top K on all streams.
- No automatic DDoS detection: frequent IP addresses are signals, not proof of attack.
- No inherent 24-hour trending semantics: rolling windows require an additional design.
- No claims that CMS always outperforms an exact hash map in elapsed time.
- No hidden global map tracking every distinct key in production code.
- Do not invent experimental results or mathematical guarantees.

## 11. References for literature review
- G. Cormode and S. Muthukrishnan, *An Improved Data Stream Summary: The Count-Min Sketch and its Applications*, Journal of Algorithms 55(1), 2005. DOI: 10.1016/j.jalgor.2003.12.001.
- A. Metwally, D. Agrawal, and A. El Abbadi, *Efficient Computation of Frequent and Top-k Elements in Data Streams*, 2005. This is background on **Space-Saving**, a different algorithm from the candidate-tracking heuristic specified here.
