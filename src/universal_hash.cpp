#include "stream_hh/universal_hash.hpp"

#include <limits>
#include <random>
#include <stdexcept>

namespace stream_hh {
namespace {

static_assert(std::numeric_limits<unsigned char>::digits == 8,
              "UniversalHash requires 8-bit bytes.");

bool is_prime(std::uint32_t value)
{
    if (value < 2) {
        return false;
    }
    if (value % 2 == 0) {
        return value == 2;
    }
    // Dijeljenje izbjegava overflow izraza divisor * divisor.
    for (std::uint32_t divisor = 3; divisor <= value / divisor; divisor += 2) {
        if (value % divisor == 0) {
            return false;
        }
    }
    return true;
}

} // namespace

UniversalHash::UniversalHash(std::uint64_t seed, std::uint32_t width, std::size_t max_key_length): width_(width)
{
    if (width < 257 || !is_prime(width)) {
        throw std::invalid_argument("Hash width must be prime and at least 257.");
    }

    std::mt19937_64 generator{seed};
    std::uniform_int_distribution<std::uint32_t> distribution{0, width - 1};
    coefficients_.reserve(max_key_length);
    for (std::size_t i = 0; i < max_key_length; ++i) {
        coefficients_.push_back(distribution(generator));
    }
}

std::uint32_t UniversalHash::operator()(std::string_view key) const
{
    if (key.size() > coefficients_.size()) {
        throw std::length_error("Key exceeds the configured maximum byte length.");
    }

    std::uint64_t result = 0;
    for (std::size_t i = 0; i < key.size(); ++i) {
        // Konverzija preko unsigned char pravilno tretira i bajtove 128..255.
        const auto symbol = static_cast<std::uint64_t>(
                                static_cast<unsigned char>(key[i])) + 1;
        result = (result + static_cast<std::uint64_t>(coefficients_[i]) * symbol)
                 % width_;
    }
    return static_cast<std::uint32_t>(result);
}

std::uint32_t UniversalHash::width() const noexcept
{
    return width_;
}

std::size_t UniversalHash::max_key_length() const noexcept
{
    return coefficients_.size();
}

} // namespace stream_hh
