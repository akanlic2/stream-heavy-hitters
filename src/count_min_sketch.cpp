#include "stream_hh/count_min_sketch.hpp"

#include <algorithm>
#include <limits>
#include <random>
#include <stdexcept>

namespace stream_hh {

CountMinSketch::CountMinSketch(std::uint64_t seed,
                               std::uint32_t width,
                               std::size_t depth,
                               std::size_t max_key_length)
    : width_(width)
{
    if (depth == 0) {
        throw std::invalid_argument("CMS depth must be at least one.");
    }

    // Štiti dijeljenje ispod; ostala ograničenja širine provjerava UniversalHash.
    if (width == 0) {
        throw std::invalid_argument("CMS width must be nonzero.");
    }

    // Provjera prije množenja i alokacije brojača: obuhvata i size_t granicu.
    if (depth > counters_.max_size() / width) {
        throw std::length_error("CMS dimensions exceed the counter vector limit.");
    }

    std::mt19937_64 generator{seed};
    hash_functions_.reserve(depth);
    for (std::size_t row = 0; row < depth; ++row) {
        hash_functions_.emplace_back(generator(), width, max_key_length);
    }
    counters_.assign(depth * static_cast<std::size_t>(width), 0);
}

std::uint64_t CountMinSketch::update(std::string_view key)
{
    // Svaki brojač je <= total_count_, pa ovo štiti i sve brojače od overflowa.
    if (total_count_ == std::numeric_limits<std::uint64_t>::max()) {
        throw std::overflow_error("CMS total count cannot be incremented.");
    }

    std::uint64_t result = std::numeric_limits<std::uint64_t>::max();
    for (std::size_t row = 0; row < hash_functions_.size(); ++row) {
        // Prvi hash odbija predug ključ prije upisa; svi redovi imaju isti limit.
        const auto column = hash_functions_[row](key);
        result = std::min(result, ++counters_[row * width_ + column]);
    }
    ++total_count_;
    return result;
}

std::uint64_t CountMinSketch::estimate(std::string_view key) const
{
    std::uint64_t result = std::numeric_limits<std::uint64_t>::max();
    for (std::size_t row = 0; row < hash_functions_.size(); ++row) {
        const auto column = hash_functions_[row](key);
        result = std::min(result, counters_[row * width_ + column]);
    }
    return result;
}

std::uint32_t CountMinSketch::width() const noexcept
{
    return width_;
}

std::size_t CountMinSketch::depth() const noexcept
{
    return hash_functions_.size();
}

std::uint64_t CountMinSketch::total_count() const noexcept
{
    return total_count_;
}

} // namespace stream_hh
