#pragma once

#include "stream_hh/count_min_sketch.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace stream_hh {

struct Candidate {
    std::string key;
    std::uint64_t priority = 0;
};

// Indeksirani min-heap: najviše `capacity` kandidata, bez duplikata ključeva.
// Poredak: manji prioritet je "manji"; kod jednakih prioriteta manji ključ
// (leksikografski po bajtovima) je "manji". Korijen je najmanji kandidat.
class CandidateHeap {
public:
    // capacity mora biti >= 1, inače invalid_argument.
    explicit CandidateHeap(std::size_t capacity);

    // Baca invalid_argument ako ključ već postoji, length_error ako je heap pun.
    void insert(std::string key, std::uint64_t priority);

    // Samo povećanje (jednakost je dozvoljena). Baca out_of_range ako ključa
    // nema, invalid_argument ako bi se prioritet smanjio.
    void increase_priority(std::string_view key, std::uint64_t new_priority);

    // Kao increase_priority, ali za nepostojeći ključ vraća false i ništa ne
    // mijenja. Za postojeći ključ vraća true.
    bool try_increase_priority(std::string_view key, std::uint64_t new_priority);

    // Izbacuje korijen i na njegovo mjesto upisuje novi ključ.
    // Baca logic_error ako je heap prazan, invalid_argument ako ključ već postoji.
    void replace_min(std::string key, std::uint64_t priority);

    // Baca logic_error ako je heap prazan.
    [[nodiscard]] const Candidate& min() const;
    [[nodiscard]] bool contains(std::string_view key) const;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t capacity() const noexcept;
    [[nodiscard]] bool full() const noexcept;
    [[nodiscard]] const std::vector<Candidate>& candidates() const noexcept;

    // Provjerava sve invarijante (veličina, mapa, heap svojstvo).
    [[nodiscard]] bool check_invariants() const;

private:
    [[nodiscard]] static bool less(const Candidate& a, const Candidate& b);
    void swap_nodes(std::size_t i, std::size_t j);
    void sift_up(std::size_t index);
    void sift_down(std::size_t index);

    // Heš po string_view: mapa tada traži ključ bez pravljenja std::string kopije.
    struct KeyHash {
        using is_transparent = void;
        std::size_t operator()(std::string_view key) const noexcept
        {
            return std::hash<std::string_view>{}(key);
        }
    };

    std::size_t capacity_;
    std::vector<Candidate> heap_;
    std::unordered_map<std::string, std::size_t, KeyHash, std::equal_to<>> positions_;
};

// Vlasnik CMS-a; jedini koji ga ažurira.
class HeavyHitters {
public:
    // max_candidates (M) >= 1; ostali parametri idu u CountMinSketch.
    HeavyHitters(std::size_t max_candidates,
                 std::uint64_t seed,
                 std::uint32_t width = 257,
                 std::size_t depth = 5,
                 std::size_t max_key_length = 256);

    // Jedno pojavljivanje ključa: tačno jedan cms.update, čiju procjenu koristi heap.
    // Predug ključ baca length_error i ne mijenja ni CMS ni kandidate.
    void process(std::string_view key);

    // Najviše k kandidata sa svježim procjenama, opadajuće po procjeni, jednaki
    // rastuće po ključu. k = 0 daje praznu listu, k > M baca invalid_argument.
    // Ne mijenja heap.
    [[nodiscard]] std::vector<Candidate> top_k(std::size_t k) const;

    [[nodiscard]] const CountMinSketch& cms() const noexcept;
    [[nodiscard]] const CandidateHeap& heap() const noexcept;

private:
    CountMinSketch cms_;
    CandidateHeap heap_;
};

} // namespace stream_hh
