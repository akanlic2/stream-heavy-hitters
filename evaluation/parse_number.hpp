#pragma once

#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <system_error>

namespace stream_hh::evaluation {

inline std::uint64_t parse_number(const std::string& name,
                                  const std::string& text,
                                  std::uint64_t min,
                                  std::uint64_t max)
{
    std::uint64_t value = 0;
    const char* const end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || stop != end || value < min || value > max) {
        throw std::invalid_argument(name + " mora biti cijeli broj od " + std::to_string(min) +
                                    " do " + std::to_string(max) + ".");
    }
    return value;
}

} // namespace stream_hh::evaluation
