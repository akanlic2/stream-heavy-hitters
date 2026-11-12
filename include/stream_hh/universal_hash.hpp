#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace stream_hh {

// Dot-product hash za stringove do max_key_length bajtova.
// Univerzalnost vrijedi u modelu nezavisnih, ravnomjernih koeficijenata.
class UniversalHash {
public:
    // Seed je eksplicitan radi ponovljivih eksperimenata.
    // width mora biti prost broj >= 257; neispravan width baca invalid_argument.
    explicit UniversalHash(std::uint64_t seed,
                           std::uint32_t width = 257,
                           std::size_t max_key_length = 256);

    // Prazan ključ daje 0. Predug ključ baca length_error, bez skraćivanja.
    [[nodiscard]] std::uint32_t operator()(std::string_view key) const;
    [[nodiscard]] std::uint32_t width() const noexcept;
    [[nodiscard]] std::size_t max_key_length() const noexcept;

private:
    std::uint32_t width_;
    std::vector<std::uint32_t> coefficients_;
};

} // namespace stream_hh
