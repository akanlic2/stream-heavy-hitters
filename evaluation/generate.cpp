#include "parse_number.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {

using stream_hh::evaluation::parse_number;

constexpr std::uint64_t max_length = 100'000'000;
constexpr std::uint64_t max_keys = 10'000'000;
constexpr double max_skew = 10.0;
constexpr std::size_t heavy_keys = 10;

struct Options {
    std::string output;
    std::string order = "random";
    std::size_t length = 0;
    std::size_t keys = 0;
    double skew = 1.0;
    std::uint64_t seed = 1;
};

double parse_skew(const std::string& text)
{
    double value = 0.0;
    const char* const end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || stop != end || !(value >= 0.0 && value <= max_skew)) {
        throw std::invalid_argument("--skew mora biti broj od 0 do 10, npr. 1.2.");
    }
    return value;
}

Options parse_options(int argc, char* argv[])
{
    constexpr std::uint64_t max_seed = std::numeric_limits<std::uint64_t>::max();

    Options options;
    std::set<std::string> seen;

    for (int i = 1; i < argc; i += 2) {
        const std::string name = argv[i];
        if (i + 1 == argc) {
            throw std::invalid_argument("Nedostaje vrijednost za " + name + ".");
        }
        const std::string value = argv[i + 1];
        if (!seen.insert(name).second) {
            throw std::invalid_argument("Argument " + name + " je naveden vise puta.");
        }

        if (name == "--output") {
            options.output = value;
        } else if (name == "--length") {
            options.length = parse_number(name, value, 1, max_length);
        } else if (name == "--keys") {
            options.keys = parse_number(name, value, 1, max_keys);
        } else if (name == "--skew") {
            options.skew = parse_skew(value);
        } else if (name == "--seed") {
            options.seed = parse_number(name, value, 0, max_seed);
        } else if (name == "--order") {
            if (value != "random" && value != "heavy_first" && value != "heavy_last") {
                throw std::invalid_argument(
                    "--order mora biti random, heavy_first ili heavy_last.");
            }
            options.order = value;
        } else {
            throw std::invalid_argument("Nepoznat argument " + name + ".");
        }
    }

    for (const std::string name : {"--output", "--length", "--keys"}) {
        if (!seen.contains(name)) {
            throw std::invalid_argument("Nedostaje obavezan argument " + name + ".");
        }
    }
    return options;
}

std::vector<std::size_t> generate_ranks(const Options& options)
{
    // Zipf: P(r) je proporcionalno 1 / r^s.
    std::vector<double> weights;
    for (std::size_t rank = 1; rank <= options.keys; ++rank) {
        weights.push_back(1.0 / std::pow(static_cast<double>(rank), options.skew));
    }

    std::mt19937_64 generator{options.seed};
    std::discrete_distribution<std::size_t> distribution(weights.begin(), weights.end());

    std::vector<std::size_t> ranks;
    for (std::size_t i = 0; i < options.length; ++i) {
        ranks.push_back(distribution(generator) + 1);
    }
    return ranks;
}

void apply_order(const std::string& order, std::vector<std::size_t>& ranks)
{
    if (order == "heavy_first") {
        std::stable_partition(ranks.begin(), ranks.end(),
                              [](std::size_t rank) { return rank <= heavy_keys; });
    } else if (order == "heavy_last") {
        std::stable_partition(ranks.begin(), ranks.end(),
                              [](std::size_t rank) { return rank > heavy_keys; });
    }
}

void write_stream(const std::string& path, const std::vector<std::size_t>& ranks)
{
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        throw std::runtime_error("Ne mogu otvoriti izlaznu datoteku " + path + ".");
    }
    for (const std::size_t rank : ranks) {
        output << "key-" << rank << '\n';
    }
    output.close();
    if (!output) {
        throw std::runtime_error("Upis u datoteku " + path + " nije uspio.");
    }
}

void print_statistics(const Options& options, const std::vector<std::size_t>& ranks)
{
    std::vector<std::size_t> counts(options.keys, 0);
    for (const std::size_t rank : ranks) {
        ++counts[rank - 1];
    }
    std::sort(counts.begin(), counts.end(), std::greater<>{});

    std::size_t distinct = 0;
    std::size_t top_10 = 0;
    for (std::size_t i = 0; i < counts.size(); ++i) {
        if (counts[i] > 0) {
            ++distinct;
        }
        if (i < heavy_keys) {
            top_10 += counts[i];
        }
    }

    const double length = static_cast<double>(ranks.size());
    std::cout << std::fixed << std::setprecision(2)
              << "Tok: N=" << ranks.size() << "  mogucih kljuceva=" << options.keys
              << "  s=" << options.skew << "  seed=" << options.seed
              << "  redoslijed=" << options.order << '\n'
              << "Razlicitih kljuceva u toku: " << distinct << '\n'
              << "Udio najcesceg kljuca:      " << 100.0 * static_cast<double>(counts[0]) / length
              << " %\n"
              << "Udio 10 najcescih kljuceva: " << 100.0 * static_cast<double>(top_10) / length
              << " %\n";
}

} // namespace

int main(int argc, char* argv[])
{
    Options options;
    try {
        options = parse_options(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Greska: " << error.what() << '\n'
                  << "Upotreba: stream_hh_generate --output DATOTEKA --length N --keys n\n"
                  << "          [--skew s] [--seed S] [--order random|heavy_first|heavy_last]\n";
        return 2;
    }

    try {
        std::vector<std::size_t> ranks = generate_ranks(options);
        apply_order(options.order, ranks);
        write_stream(options.output, ranks);
        print_statistics(options, ranks);
        std::cout << "Tok upisan u " << options.output << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Greska: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
