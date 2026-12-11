#include "stream_hh/universal_hash.hpp"

#include <cstdint>
#include <exception>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>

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

void test_defaults_and_repeatability()
{
    const stream_hh::UniversalHash first{42};
    const stream_hh::UniversalHash second{42};
    require(first.width() == 257, "Default width must be 257.");
    require(first.max_key_length() == 256, "Default byte limit must be 256.");
    require(first("") == 0, "Empty key must hash to zero.");
    for (const std::string key : {"192.0.2.1", "#algoritmi", "news-42"}) {
        require(first(key) == first(key), "Repeated queries must be stable.");
        require(first(key) == second(key), "Same seed must reproduce the hash.");
        require(first(key) < first.width(), "Column must be within range.");
    }
}

void test_invalid_widths()
{
    for (const std::uint32_t width : {0U, 1U, 2U, 251U, 256U, 258U, 65535U,
                                     std::numeric_limits<std::uint32_t>::max()}) {
        require_throws<std::invalid_argument>([width] {
            const stream_hh::UniversalHash hash{42, width};
        }, "Invalid width must be rejected.");
    }
}

void test_length_limits()
{
    const stream_hh::UniversalHash hash{42, 509, 4};
    require(hash.width() == 509, "Custom prime width must be retained.");
    require(hash.max_key_length() == 4, "Custom byte limit must be retained.");
    require(hash("abcd") < 509, "Key exactly at the limit must be accepted.");
    require_throws<std::length_error>([&hash] { (void)hash("abcde"); },
                                     "Overlong key must be rejected.");

    const stream_hh::UniversalHash empty_only{42, 257, 0};
    require(empty_only("") == 0, "Zero byte limit must allow the empty key.");
    require_throws<std::length_error>([&empty_only] { (void)empty_only("x"); },
                                     "Zero byte limit must reject nonempty keys.");
}

void test_byte_encoding_and_arithmetic()
{
    // Reprodukujemo parametre porodice; očekivanja računamo za kontrolisane
    // ključeve, uključujući nulti bajt, različite pozicije i najveći bajt.
    for (const std::uint32_t width : {257U, 263U, 509U, 4294967291U}) {
        constexpr std::uint64_t seed = 123;
        std::mt19937_64 generator{seed};
        std::uniform_int_distribution<std::uint32_t> distribution{0, width - 1};
        const std::uint64_t a0 = distribution(generator);
        const std::uint64_t a1 = distribution(generator);
        const stream_hh::UniversalHash hash{seed, width, 256};

        for (unsigned int byte = 0; byte < 256; ++byte) {
            const std::string key(1, static_cast<char>(static_cast<unsigned char>(byte)));
            const auto expected = (a0 * (byte + 1)) % width;
            require(hash(key) == expected, "Each byte must use unsigned value + 1.");
        }
        require(hash(std::string("A\0", 2)) == (66 * a0 + a1) % width,
                "Embedded zero must contribute at its own position.");
        require(hash(std::string("\0A", 2)) == (a0 + 66 * a1) % width,
                "Positions must use their corresponding coefficients.");

        // Nezavisno očekivanje za 256 bajtova vrijednosti 255. Zbir koeficijenata
        // stane u uint64_t; odgođena redukcija provjerava redukciju unutar petlje.
        std::uint64_t coefficient_sum = a0 + a1;
        for (unsigned int i = 2; i < 256; ++i) {
            coefficient_sum += distribution(generator);
        }
        const std::string high_bytes(256, static_cast<char>(static_cast<unsigned char>(255)));
        require(hash(high_bytes) == (256 * coefficient_sum) % width,
                "Long high-byte input must avoid arithmetic overflow.");
    }
}

} // namespace

int main()
{
    try {
        test_defaults_and_repeatability();
        test_invalid_widths();
        test_length_limits();
        test_byte_encoding_and_arithmetic();
        std::cout << "UniversalHash: all checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "UniversalHash test failed: " << error.what() << '\n';
        return 1;
    }
}
