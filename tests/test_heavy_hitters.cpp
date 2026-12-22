#include "stream_hh/heavy_hitters.hpp"
#include "stream_hh/universal_hash.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

using stream_hh::CandidateHeap;
using stream_hh::HeavyHitters;

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Exception, typename Action>
void require_throws(Action action, const char* message)
{
    try {
        action();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

void test_repeated_key_no_duplicate()
{
    HeavyHitters hh{3, 42};
    for (int i = 0; i < 10; ++i) {
        hh.process("a");
    }
    require(hh.heap().size() == 1, "Repeated key must not create duplicates.");
    require(hh.heap().candidates()[0].priority == 10, "Priority must follow count.");
    require(hh.heap().check_invariants(), "Invariants must hold.");
}

void test_total_count_is_n()
{
    HeavyHitters hh{2, 42};
    const std::vector<std::string> keys{"a", "b", "a", "c", "d", "a", "b"};
    for (const auto& key : keys) {
        hh.process(key);
    }
    require(hh.cms().total_count() == keys.size(), "CMS must be updated once per element.");
}

void test_capacity_one()
{
    HeavyHitters hh{1, 42};
    hh.process("a");
    hh.process("b"); // jednako: a ostaje
    require(hh.heap().contains("a") && !hh.heap().contains("b"), "Tie must keep incumbent.");
    hh.process("b"); // b=2 > a=1: zamjena
    require(hh.heap().contains("b") && !hh.heap().contains("a"), "Strictly larger must replace.");
    require(hh.heap().size() == 1 && hh.heap().check_invariants(), "Size must stay one.");
    const auto top = hh.top_k(1);
    require(top.size() == 1 && top[0].key == "b" && top[0].priority == 2, "Top-1 must be b=2.");
}

void test_root_replacement()
{
    HeavyHitters hh{2, 42};
    for (const char* key : {"a", "a", "a", "b", "c", "c"}) {
        hh.process(key);
    }
    // a=3, b=1 kandidati; c=1 ne ulazi, drugi c=2 > min(b)=1 zamjenjuje b.
    require(hh.heap().contains("a") && hh.heap().contains("c"), "c must replace b.");
    require(!hh.heap().contains("b"), "b must be evicted.");
    require(hh.heap().check_invariants(), "Invariants must hold.");
}

void test_equal_estimates()
{
    HeavyHitters hh{2, 42};
    for (const char* key : {"a", "b", "c"}) {
        hh.process(key);
        require(hh.cms().estimate(key) == 1, "Test assumes no collisions for this seed.");
    }
    require(hh.heap().contains("a") && hh.heap().contains("b"), "Incumbents must stay on tie.");
    require(!hh.heap().contains("c"), "Equal estimate must not evict.");

    const auto top = hh.top_k(2);
    require(top.size() == 2 && top[0].key == "a" && top[1].key == "b",
            "Equal estimates must be sorted ascending by key.");
}

void test_stale_priority()
{
    // Politika 1 (ODLUKE.md §8): prioritet kandidata se osvježava samo kad
    // stigne baš taj ključ. Test namjerno zavisi od načina na koji CMS izvodi
    // seedove redova (red 0 dobija prvi izlaz mt19937_64{seed}); ako se to
    // promijeni, pad testa je poželjan signal.
    std::mt19937_64 generator{42};
    const stream_hh::UniversalHash row_hash{generator(), 257, 32};

    // Jedan red: među 258 ključeva bar dva moraju imati istu kolonu.
    std::unordered_map<std::uint32_t, std::string> seen;
    std::string x;
    std::string y;
    for (std::size_t i = 0; i <= 257 && x.empty(); ++i) {
        const auto key = "key-" + std::to_string(i);
        const auto [position, inserted] = seen.emplace(row_hash(key), key);
        if (!inserted) {
            x = position->second;
            y = key;
        }
    }
    require(!x.empty(), "Pigeonhole collision was not found.");

    HeavyHitters hh{4, 42, 257, 1, 32};
    hh.process(x);
    for (int i = 0; i < 5; ++i) {
        hh.process(y);
    }

    std::uint64_t stored = 0;
    for (const auto& c : hh.heap().candidates()) {
        if (c.key == x) {
            stored = c.priority;
        }
    }
    require(stored == 1, "Stored priority of x must stay stale (1).");
    require(hh.cms().estimate(x) == 6, "x must share the counter with y.");

    std::uint64_t fresh = 0;
    for (const auto& c : hh.top_k(4)) {
        if (c.key == x) {
            fresh = c.priority;
        }
    }
    require(fresh == 6, "top_k must report the fresh estimate of x.");
    require(hh.heap().check_invariants(), "Invariants must hold.");
}

void test_late_popular_key()
{
    // Ključni uvid: x ulazi iako je tri puta odbijen, jer CMS broji i
    // odbijena pojavljivanja; kad procjena pređe korijen, x zamjenjuje "a".
    HeavyHitters hh{4, 42};
    for (const char* key : {"a", "b", "c", "d"}) {
        for (int i = 0; i < 3; ++i) {
            hh.process(key);
        }
    }
    for (const char* key : {"a", "b", "c", "d"}) {
        require(hh.cms().estimate(key) == 3, "Test assumes no collisions for this seed.");
    }
    require(hh.cms().estimate("x") == 0, "Test assumes no collisions for this seed.");

    for (std::uint64_t i = 1; i <= 3; ++i) {
        hh.process("x");
        require(hh.cms().estimate("x") == i, "Estimate of x must equal its count.");
        require(!hh.heap().contains("x"), "x must be rejected while estimate <= 3.");
        require(hh.heap().check_invariants(), "Invariants must hold.");
    }

    hh.process("x");
    require(hh.heap().contains("x"), "x must enter on the fourth occurrence.");
    require(!hh.heap().contains("a"), "Root a (smallest key on tie) must be evicted.");
    require(hh.heap().contains("b") && hh.heap().contains("c") && hh.heap().contains("d"),
            "b, c and d must stay.");
    require(hh.heap().check_invariants(), "Invariants must hold.");
}

void test_top_k_bounds_and_order()
{
    HeavyHitters hh{3, 42};
    require(hh.top_k(0).empty(), "k = 0 must give an empty list.");
    require(hh.top_k(3).empty(), "Empty heap gives an empty list.");
    require_throws<std::invalid_argument>([&] { (void)hh.top_k(4); }, "k > M must throw.");

    for (const char* key : {"x", "y", "y", "z", "z", "z"}) {
        hh.process(key);
    }
    const auto before = hh.heap().candidates();
    const auto top = hh.top_k(2);
    require(top.size() == 2 && top[0].key == "z" && top[0].priority == 3
                && top[1].key == "y" && top[1].priority == 2,
            "Top-2 must be z=3, y=2.");
    const auto& after = hh.heap().candidates();
    require(before.size() == after.size(), "top_k must not change the heap.");
    for (std::size_t i = 0; i < before.size(); ++i) {
        require(before[i].key == after[i].key && before[i].priority == after[i].priority,
                "top_k must not reorder the heap.");
    }
    require(hh.top_k(3).size() == 3, "k = M must return all candidates.");
}

void test_too_long_key()
{
    HeavyHitters hh{2, 42};
    hh.process("a");
    const std::string long_key(300, 'k');
    require_throws<std::length_error>([&] { hh.process(long_key); }, "Long key must throw.");
    require(hh.cms().total_count() == 1, "Long key must not change the CMS.");
    require(hh.heap().size() == 1 && hh.heap().check_invariants(),
            "Long key must not change the heap.");
}

void test_invalid_construction()
{
    require_throws<std::invalid_argument>([] { const CandidateHeap heap{0}; },
                                          "M = 0 must be rejected.");
    require_throws<std::invalid_argument>([] { const HeavyHitters hh{0, 42}; },
                                          "M = 0 must be rejected.");
}

void test_heap_error_cases()
{
    CandidateHeap heap{1};
    require_throws<std::logic_error>([&] { (void)heap.min(); }, "min on empty must throw.");
    heap.insert("a", 5);
    require_throws<std::invalid_argument>([&] { heap.insert("a", 6); }, "Duplicate must throw.");
    require_throws<std::length_error>([&] { heap.insert("b", 6); }, "Full heap must throw.");
    require_throws<std::invalid_argument>([&] { heap.increase_priority("a", 4); },
                                          "Decrease must throw.");
    require_throws<std::out_of_range>([&] { heap.increase_priority("q", 9); },
                                      "Missing key must throw.");
}

void test_try_increase_priority()
{
    CandidateHeap heap{2};
    heap.insert("a", 5);
    require(!heap.try_increase_priority("q", 9), "Missing key must return false.");
    require(heap.size() == 1 && heap.min().priority == 5, "Missing key must not change the heap.");
    require(heap.try_increase_priority("a", 7), "Existing key must return true.");
    require(heap.min().priority == 7, "Priority must be updated.");
    require_throws<std::invalid_argument>([&] { (void)heap.try_increase_priority("a", 6); },
                                          "Decrease must throw.");
    require(heap.check_invariants(), "Invariants must hold.");
}

void test_random_against_model()
{
    constexpr std::size_t capacity = 16;
    std::mt19937_64 rng{12345};
    CandidateHeap heap{capacity};
    std::map<std::string, std::uint64_t> model;

    const auto model_min = [&model] {
        auto best = model.begin();
        for (auto it = model.begin(); it != model.end(); ++it) {
            if (it->second < best->second) {
                best = it; // map je sortirana po ključu: prvi najmanji ključ pobjeđuje
            }
        }
        return best;
    };

    for (int step = 0; step < 20000; ++step) {
        const std::string key = "k" + std::to_string(rng() % 40);
        const auto priority = static_cast<std::uint64_t>(rng() % 50);
        const auto it = model.find(key);
        switch (rng() % 3) {
        case 0: // insert
            if (it == model.end() && model.size() < capacity) {
                heap.insert(key, priority);
                model[key] = priority;
            }
            break;
        case 1: // increase
            if (it != model.end()) {
                const auto new_priority = it->second + rng() % 5;
                heap.increase_priority(key, new_priority);
                it->second = new_priority;
            }
            break;
        default: // replace_min
            if (it == model.end() && model.size() == capacity) {
                model.erase(model_min());
                heap.replace_min(key, priority);
                model[key] = priority;
            }
            break;
        }
        require(heap.check_invariants(), "Invariants must hold after every operation.");
        require(heap.size() == model.size(), "Size must match the model.");
        for (const auto& entry : model) {
            require(heap.contains(entry.first), "Heap must contain every model key.");
        }
        if (!model.empty()) {
            const auto expected = model_min();
            require(heap.min().key == expected->first && heap.min().priority == expected->second,
                    "Minimum must match the model.");
        }
    }
    for (const auto& c : heap.candidates()) {
        require(model.at(c.key) == c.priority, "Priorities must match the model.");
    }
}

} // namespace

int main()
{
    try {
        test_repeated_key_no_duplicate();
        test_total_count_is_n();
        test_capacity_one();
        test_root_replacement();
        test_equal_estimates();
        test_stale_priority();
        test_late_popular_key();
        test_top_k_bounds_and_order();
        test_too_long_key();
        test_invalid_construction();
        test_heap_error_cases();
        test_try_increase_priority();
        test_random_against_model();
    } catch (const std::exception& error) {
        std::cerr << "FAILED: " << error.what() << '\n';
        return 1;
    }
    std::cout << "heavy_hitters tests passed\n";
    return 0;
}
