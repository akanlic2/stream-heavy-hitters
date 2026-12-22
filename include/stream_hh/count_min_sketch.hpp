#pragma once

#include "stream_hh/universal_hash.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace stream_hh {

// CMS za jedinična povećanja frekvencije. Ne čuva identitete ključeva.
class CountMinSketch {
public:
    // width mora biti prost broj >= 257, a depth mora biti barem 1.
    explicit CountMinSketch(std::uint64_t seed,
                            std::uint32_t width = 257,
                            std::size_t depth = 5,
                            std::size_t max_key_length = 256);

    // Dodaje jedno pojavljivanje i vraća novu procjenu, istu kao estimate(key)
    // odmah poslije. Predug ključ ili overflow ne mijenjaju stanje.
    std::uint64_t update(std::string_view key);

    // Vraća minimum brojača; procjena odsutnog ključa može biti pozitivna.
    [[nodiscard]] std::uint64_t estimate(std::string_view key) const;
    [[nodiscard]] std::uint32_t width() const noexcept;
    [[nodiscard]] std::size_t depth() const noexcept;
    [[nodiscard]] std::uint64_t total_count() const noexcept;

private:
    std::uint32_t width_;
    std::vector<std::uint64_t> counters_;
    std::vector<UniversalHash> hash_functions_;
    std::uint64_t total_count_ = 0;
};

} // namespace stream_hh
