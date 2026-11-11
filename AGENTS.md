# AGENTS.md — stream-heavy-hitters

## Project purpose
Build a small, reusable C++20 streaming-data library and CLI to estimate element frequencies with Count-Min Sketch (CMS) and to maintain an **approximate** Top-K candidate list. All public keys are `std::string` (hashed as raw bytes), so the same implementation works for IP addresses, hashtags, and content IDs. This is an educational project for an Advanced Algorithms and Data Structures course.

**Read `ARCHITECTURE.md` before modifying core code.** Treat it as the agreed algorithmic specification. If implementation details would conflict with that document, explain the conflict and propose a change instead of silently changing the algorithm.

## Immutable core decisions
- C++20, CMake, CTest; prefer the C++ standard library. Target Linux GCC/Clang; unsigned `__int128` is permitted and must be clearly documented as a portability constraint.
- Core functionality is in a reusable library, independent of CLI input/output.
- Insert-only events: each `update(key)` adds exactly one occurrence. No deletes, sliding windows, threading, databases, network APIs, or GUI in the initial scope.
- CMS: `d × w` `uint64_t` counters, row-major contiguous storage; `update` increments one bucket in each row, `estimate` returns the minimum across rows.
- String hashing: independently sampled affine linear hashes over the prime field `p = 2^61 - 1`, using key length and each byte position. The **same parameters must be reused** on every update/query. Do NOT replace these hashes with `std::hash`, FNV, fixed-base polynomial hashing, or a preliminary 64-bit fingerprint.
- Keys are byte strings; case, encoding, and textual canonicalization belong to the input adapter. Support embedded zero bytes in library APIs. Default maximum key length: 1024 bytes; validate and reject longer keys explicitly. This limit may be configurable.
- For each CMS row independently sample a random bias, a length coefficient, and one coefficient per supported byte position, uniformly in `[0, p-1]`. With pairwise distinct supported byte strings, the resulting *field-valued* hashes are pairwise independent. Final `% w` introduces tiny output-range bias: do not claim an exact `1/w` collision probability after reduction.
- Top-K: maintain at most `M` distinct original string candidates (`M >= K`; suggested default `M = 4K`). Use a binary **min-heap with explicit indexed updates** plus a map `key -> heap index`. Do not use `std::priority_queue` with stale duplicates.
- Top-K is a **candidate heuristic**, not an exact top-K guarantee and not a proven Space-Saving implementation. CMS is the sole source of reported estimated frequencies. State these limitations in README and results.
- Use a fixed random seed for reproducible tests, and a configurable seed for runs. Never reseed on individual updates.

## Detailed behavioral contract
1. Validate configuration: `w >= 1`, `d >= 1`, `M >= K >= 1`, `w <= p`, valid finite positive `epsilon` and `0 < delta < 1` when epsilon/delta configuration is used. Check multiplication/allocation overflow.
2. Provide two CMS configuration modes: explicit `(w, d)` and `(epsilon, delta)` with standard nominal dimensions `w = ceil(e/epsilon)`, `d = ceil(ln(1/delta))`. Explain that the exact theoretical statement assumes an appropriately universal distribution to buckets and that the chosen field-to-bucket reduction has negligible bias.
3. Hash each key independently for every row using `(bias + lengthCoeff * size + sum(positionCoeff[j] * byte[j])) mod p`, then `% w`. Use 128-bit unsigned intermediates for multiplication; reduce safely, do not overflow 64-bit intermediates.
4. `update(key)`: update CMS first; then get `estimated = estimate(key)` and update candidate tracker. For an existing candidate, update its cached estimate and restore heap order; for an unseen candidate, insert if space exists, else replace the minimum only if `estimated > min.cached_estimate` (ties do not replace). Maintain accurate map indices on every swap.
5. Cached candidate estimates can become stale when other keys increment colliding CMS buckets. Document this. For `topK()`, recompute current CMS estimates of all stored candidates, sort descending by estimate (then ascending by key), return first `K`. This does **not** recover previously evicted keys.
6. Add overflow handling for CMS counters and total event count; use `uint64_t` and reject updates that would overflow, ideally before mutating the sketch. Avoid partial updates on rejected input.
7. Expose a clear public interface similar to `CountMinSketch::update/estimate`, `HeavyHittersTracker::update/estimate/topK`; keep the hashed-string implementation internal and testable.
8. No global mutable state. Prefer RAII, `const`, strong ownership, `std::vector`, and helpful error messages.

## Deliverables / repository layout
```
include/streamhh/   public headers
src/                hashing, CMS, indexed heap, tracker
app/                CLI and file input/output
examples/           small, reviewable toy streams
tests/              unit/integration tests
scripts/            optional Python plotting (pandas/matplotlib)
results/            reproducible output examples (not fabricated measurements)
docs/               additional design notes
CMakeLists.txt
README.md
AGENTS.md
ARCHITECTURE.md
```
Implement in small, verifiable increments: (1) hashing, (2) CMS, (3) indexed min-heap, (4) tracker, (5) CLI, (6) examples/plots/docs. Do not generate everything at once without running tests at each stage.

## Required testing
- Unit tests for hash determinism with fixed seed; support for empty keys, embedded `\0`, punctuation, IPv4/IPv6 text, UTF-8 byte strings, and keys at the length boundary.
- Validate range `0 <= h < w`, independence of row parameters (through deterministic seed inspection/tests), and compare implementation against a simple reference modulo-field computation for short strings.
- CMS correctness without collisions on selected toy inputs; exact counts on single-key streams; CMS never underestimates in insertion-only operation; explicit collision example; reproducibility after fresh construction with same seed.
- Indexed-heap invariants after every insert/update/replace; consistency of heap map and no duplicate candidates; capacity never exceeds `M`.
- Tracker test on a hand-constructed stream and adversarial streams including late-arriving popular keys and deliberate collisions. Do not demand exact top-K in all such tests; measure and describe misses.
- Reference exact frequencies using `std::unordered_map` **only in tests/evaluation**, not for unbounded storage in the library.
- Runtime tests for invalid params, overflow guards, empty inputs, and stable output ordering on ties.
- CTest must succeed before marking a task complete. Run sanitizer-enabled builds when possible.

## Evaluation (focused, not an exhaustive benchmark campaign)
- Demonstrate a hand-checkable stream and a different-domain dataset using the same executable; do not modify core algorithms between datasets.
- Show Top-K candidate list and estimated frequencies; compare with exact counts on a small offline validation set, e.g. absolute error and Recall@K. Include plots only when based on actual measured data.
- Explain memory separately: CMS counters `8*d*w` bytes, hash coefficients approximately `8*d*(max_key_bytes+2)` bytes, candidate strings/map/heap bounded by `M` and key length; do not misleadingly call the *whole application* `O(dw)` memory.
- Complexity for key length `L`: CMS hash/update/query `O(d*L)`, tracker update `O(d*L + log M)` expected map operations, topK `O(M*d*Lmax + M log M)` if all stored candidates are re-estimated. Do not claim unconditional `O(1)` for string updates.

## Engineering workflow for Codex
- Before each change, briefly state which architecture requirement it satisfies.
- Implement/tests together, run `cmake -S . -B build`, `cmake --build build`, and `ctest --test-dir build --output-on-failure` (adapt flags as needed).
- Keep code understandable to both students; prefer direct algorithms and explanatory comments for non-obvious invariants.
- Never invent benchmark results, references, or features; mark incomplete items explicitly.
- If the requested feature changes the algorithm or its mathematical guarantees, request a decision instead of silently improvising.
- Do not implement Space-Saving unless it is explicitly requested as a later alternative/comparison.
