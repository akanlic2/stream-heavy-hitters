#include "stream_hh/heavy_hitters.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

// Interaktivna demonstracija: korisnik unosi IP adrese jednu po jednu, a
// program nakon svake ispisuje CMS procjenu i trenutnu približnu Top-K listu.
// Aplikacija je samo ulazni adapter: biblioteka ne zna da su ključevi IP adrese.

namespace {

// Parametri koji se ne traže od korisnika. Mijenjaju se ručno ovdje.
constexpr std::size_t candidates_per_k = 4;  // M = 4 * K: početni izbor, obrazlaže ga eksperiment M/K
constexpr std::uint64_t seed = 42;           // isti seed daje iste rezultate
constexpr std::uint32_t cms_width = 257;     // w: prost broj >= 257
constexpr std::size_t cms_depth = 5;         // d: broj redova / heš funkcija
constexpr std::size_t max_key_length = 256;  // najduži ključ u bajtovima
constexpr std::size_t max_k = 1'000'000;     // razumna gornja granica za unos K

// Uklanja razmake, tabove i '\r' (Windows kraj reda) s oba kraja linije.
// Ovo je jedina obrada ulaza; IP adresa se ne provjerava niti normalizuje.
std::string trim(const std::string& text)
{
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

// Ispisuje prompt i čita jednu liniju. Vraća false na kraju ulaza (EOF).
bool read_line(std::string_view prompt, std::string& line)
{
    std::cout << prompt << std::flush;
    if (!std::getline(std::cin, line)) {
        return false;
    }
    line = trim(line);
    return true;
}

// Traži K dok unos ne bude cijeli broj od 1 do max_k. Vraća 0 na kraju ulaza.
std::size_t ask_k()
{
    std::string line;
    while (read_line("K, broj adresa u Top-K listi: ", line)) {
        std::size_t value = 0;
        const char* const end = line.data() + line.size();
        // from_chars cijelu liniju mora pročitati kao broj; ne prihvata znak minus.
        const auto [stop, error] = std::from_chars(line.data(), end, value);
        if (error == std::errc{} && stop == end && value >= 1 && value <= max_k) {
            return value;
        }
        std::cout << "Neispravan unos: ocekuje se cijeli broj od 1 do " << max_k << ".\n";
    }
    return 0;
}

void print_top_k(const std::vector<stream_hh::Candidate>& top, std::size_t k)
{
    std::cout << "Priblizna Top-" << k << " lista (CMS procjene):\n";
    for (std::size_t i = 0; i < top.size(); ++i) {
        std::cout << "  " << (i + 1) << ". " << top[i].key << "  " << top[i].priority << '\n';
    }
}

} // namespace

int main()
{
    std::cout << "stream-heavy-hitters: interaktivni Top-K za IP adrese\n"
                 "Kraj programa: Ctrl+Z pa Enter (Windows) ili Ctrl+D (Linux).\n\n";

    const std::size_t k = ask_k();
    if (k == 0) {
        std::cout << "\nKraj ulaza prije unosa K.\n";
        return 0;
    }

    const std::size_t max_candidates = candidates_per_k * k;
    stream_hh::HeavyHitters tracker{max_candidates, seed, cms_width, cms_depth, max_key_length};

    std::cout << "Konfiguracija: K=" << k << ", M=" << max_candidates << ", seed=" << seed
              << ", w=" << cms_width << ", d=" << cms_depth
              << ", max. duzina kljuca=" << max_key_length << " B\n";

    std::string ip;
    while (read_line("\nIP adresa: ", ip)) {
        if (ip.empty()) {
            std::cout << "Prazan unos se preskace.\n";
            continue;
        }
        try {
            // Jedino mjesto koje mijenja CMS i kandidate: tačno jedan update po unosu.
            tracker.process(ip);
        } catch (const std::exception& error) {
            // Predug ključ ili overflow: CMS i kandidati ostaju nepromijenjeni.
            std::cout << "Unos odbijen: " << error.what() << '\n';
            continue;
        }
        std::cout << "Procijenjen broj pojavljivanja (CMS): " << tracker.cms().estimate(ip) << '\n';
        print_top_k(tracker.top_k(k), k);
    }

    std::cout << "\nKraj ulaza. Obradjeno elemenata: " << tracker.cms().total_count() << '\n';
    return 0;
}
