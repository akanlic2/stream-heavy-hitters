#include "stream_hh/count_min_sketch.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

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

void test_empty_and_repeated_key()
{
    stream_hh::CountMinSketch cms{42};
    require(cms.width() == 257, "Default width must be 257.");
    require(cms.depth() == 5, "Default depth must be five.");
    require(cms.total_count() == 0, "Initial total must be zero.");
    require(cms.estimate("new") == 0, "Empty CMS must return zero.");
    require(cms.estimate("") == 0, "Empty key must be accepted.");
    for (std::uint64_t count = 1; count <= 100; ++count) {
        cms.update("192.0.2.1");
        require(cms.estimate("192.0.2.1") == count,
                "A stream containing one key must be counted exactly.");
        require(cms.total_count() == count, "Total must count each update once.");
    }
}

void test_invalid_parameters()
{
    require_throws<std::invalid_argument>([] {
        const stream_hh::CountMinSketch cms{42, 257, 0};
    }, "Zero depth must be rejected.");
    for (const std::uint32_t width : {0U, 1U, 251U, 256U, 258U, 65535U}) {
        require_throws<std::invalid_argument>([width] {
            const stream_hh::CountMinSketch cms{42, width};
        }, "Invalid width must be rejected.");
    }

    require_throws<std::length_error>([] {
        const auto depth = std::numeric_limits<std::size_t>::max() / 257 + 1;
        const stream_hh::CountMinSketch cms{42, 257, depth};
    }, "Overflowing dimensions must be rejected before counter allocation.");

    require_throws<std::length_error>([] {
        const auto depth = std::vector<std::uint64_t>{}.max_size() / 257 + 1;
        const stream_hh::CountMinSketch cms{42, 257, depth};
    }, "Counter capacity must be checked before counter allocation.");
}

void test_key_limits_and_failed_update()
{
    stream_hh::CountMinSketch cms{42, 509, 3, 4};
    require(cms.width() == 509 && cms.depth() == 3,
            "Custom dimensions must be retained.");
    cms.update("abcd");
    require(cms.estimate("abcd") == 1, "Key at the limit must be accepted.");
    require_throws<std::length_error>([&cms] { cms.update("abcde"); },
                                     "Overlong update must be rejected.");
    require_throws<std::length_error>([&cms] { (void)cms.estimate("abcde"); },
                                     "Overlong query must be rejected.");
    require(cms.total_count() == 1 && cms.estimate("abcd") == 1,
            "Rejected operations must not change the CMS.");

    stream_hh::CountMinSketch empty_only{42, 257, 2, 0};
    empty_only.update("");
    require(empty_only.estimate("") == 1 && empty_only.total_count() == 1,
            "Zero byte limit must allow the empty key.");
    require_throws<std::length_error>([&empty_only] { empty_only.update("x"); },
                                     "Zero byte limit must reject nonempty keys.");
    require(empty_only.total_count() == 1, "Failed update must preserve total.");
}

void test_deliberate_collision()
{
    // Jedan red: među w+1 različitih ključeva kolizija mora postojati.
    // Rekonstruišemo samo njegov hash, bez pristupa privatnim CMS brojačima.
    std::mt19937_64 generator{42};
    const stream_hh::UniversalHash hash{generator(), 257, 32};
    std::unordered_map<std::uint32_t, std::string> seen;
    for (std::size_t i = 0; i <= 257; ++i) {
        const auto key = "key-" + std::to_string(i);
        const auto column = hash(key);
        const auto [position, inserted] = seen.emplace(column, key);
        if (!inserted) {
            stream_hh::CountMinSketch cms{42, 257, 1, 32};
            for (int repetition = 0; repetition < 3; ++repetition) {
                cms.update(position->second);
            }
            require(cms.estimate(key) == 3,
                    "An absent colliding key may have a positive estimate.");
            cms.update(key);
            require(cms.estimate(key) == 4 && cms.estimate(position->second) == 4,
                    "Colliding keys must share the single row counter.");
            require(cms.total_count() == 4, "Collisions must not inflate total.");
            return;
        }
    }
    throw std::runtime_error("Pigeonhole collision was not found.");
}

void test_update_returns_estimate()
{
    stream_hh::CountMinSketch cms{42, 257, 3};
    for (int i = 0; i < 3000; ++i) {
        const std::string key = "key-" + std::to_string(i % 500);
        const std::uint64_t returned = cms.update(key);
        require(returned == cms.estimate(key),
                "update must return the estimate after the increment.");
    }
}

void test_against_row_model_and_exact_counts()
{
    constexpr std::uint64_t seed = 987;
    constexpr std::uint32_t width = 263;
    constexpr std::size_t depth = 4;
    constexpr std::size_t byte_limit = 32;
    stream_hh::CountMinSketch cms{seed, width, depth, byte_limit};
    stream_hh::CountMinSketch same_seed{seed, width, depth, byte_limit};

    // Referenca koristi zasebnu mapu kolona po redu, umjesto ravne matrice.
    std::mt19937_64 generator{seed};
    std::vector<stream_hh::UniversalHash> hashes;
    for (std::size_t row = 0; row < depth; ++row) {
        hashes.emplace_back(generator(), width, byte_limit);
    }
    std::vector<std::unordered_map<std::uint32_t, std::uint64_t>> rows(depth);
    std::unordered_map<std::string, std::uint64_t> exact;
    std::vector<std::string> keys{"", std::string("A\0B", 3),
                                  std::string(1, static_cast<char>(255)),
                                  std::string(byte_limit, 'x')};
    for (int i = 0; i < 300; ++i) {
        keys.push_back("item-" + std::to_string(i));
    }
    for (std::size_t step = 0; step < keys.size() * 3; ++step) {
        const auto& key = keys[(step * 17) % keys.size()];
        cms.update(key);
        same_seed.update(key);
        ++exact[key];
        for (std::size_t row = 0; row < depth; ++row) {
            ++rows[row][hashes[row](key)];
        }
    }

    bool rows_disagree = false;
    for (const auto& key : keys) {
        auto expected = std::numeric_limits<std::uint64_t>::max();
        const auto first_row_count = rows[0][hashes[0](key)];
        for (std::size_t row = 0; row < depth; ++row) {
            const auto count = rows[row][hashes[row](key)];
            expected = std::min(expected, count);
            rows_disagree = rows_disagree || count != first_row_count;
        }
        require(cms.estimate(key) == expected,
                "Estimate must equal the minimum across the reference rows.");
        require(cms.estimate(key) >= exact.at(key),
                "CMS must never underestimate an inserted key.");
        require(cms.estimate(key) <= cms.total_count(),
                "Estimate must never exceed the total stream size.");
        require(cms.estimate(key) == same_seed.estimate(key),
                "Same seed and stream must reproduce estimates.");
    }
    require(rows_disagree, "Reference stream must exercise different row counts.");
    require(cms.total_count() == keys.size() * 3,
            "Total must equal the number of successful updates.");
}

} // namespace

int main()
{
    try {
        test_empty_and_repeated_key();
        test_invalid_parameters();
        test_key_limits_and_failed_update();
        test_deliberate_collision();
        test_update_returns_estimate();
        test_against_row_model_and_exact_counts();
        std::cout << "CountMinSketch: all checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "CountMinSketch test failed: " << error.what() << '\n';
        return 1;
    }
}
