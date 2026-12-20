#include "eval_metrics.hpp"
#include "stream_hh/heavy_hitters.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <istream>
#include <limits>
#include <numbers>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace {

using namespace stream_hh::evaluation;

constexpr std::size_t max_key_length = 256;
constexpr std::size_t max_printed_rows = 20;
constexpr std::size_t candidates_per_k = 4;
constexpr std::uint64_t max_k = 1'000'000;
constexpr std::uint64_t min_width = 257;
constexpr std::uint64_t max_width = 4'294'967'291; // najveći prost broj koji staje u 32 bita

const std::string accuracy_header =
    "dataset,seed,k,m,width,depth,max_key_length,n_total,n_distinct,epsilon,delta,"
    "mean_absolute_error,max_absolute_error,keys_over_error_bound,"
    "heavy_keys,mean_relative_error_heavy,max_relative_error_heavy,"
    "recall_at_k,oracle_recall_at_k,"
    "cms_bytes,candidates_bytes_lb,exact_bytes_lb";

const std::string speed_header =
    "dataset,seed,k,m,width,depth,max_key_length,n_total,repeats,build_type,"
    "process_median_s,process_min_s,process_max_s,elements_per_second,top_k_median_s";

#ifdef NDEBUG
const std::string build_type = "release";
#else
const std::string build_type = "debug";
#endif

struct Options {
    std::string mode;
    std::string input;
    std::string output;
    std::string dataset;
    std::size_t k = 0;
    std::size_t m = 0;
    std::uint32_t width = 257;
    std::size_t depth = 5;
    std::uint64_t seed = 42;
    std::size_t repeats = 5;
};

std::uint64_t parse_number(const std::string& name,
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

bool is_prime(std::uint64_t number)
{
    for (std::uint64_t divisor = 2; divisor * divisor <= number; ++divisor) {
        if (number % divisor == 0) {
            return false;
        }
    }
    return number >= 2;
}

std::uint64_t next_prime(std::uint64_t number)
{
    while (!is_prime(number)) {
        ++number;
    }
    return number;
}

std::uint32_t parse_width(const std::string& text)
{
    const std::uint64_t width = parse_number("--width", text, min_width, max_width);
    if (!is_prime(width)) {
        throw std::invalid_argument("--width mora biti prost broj; prvi veci je " +
                                    std::to_string(next_prime(width)) + ".");
    }
    return static_cast<std::uint32_t>(width);
}

Options parse_options(int argc, char* argv[])
{
    constexpr std::uint64_t max_size = std::numeric_limits<std::size_t>::max();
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

        if (name == "--mode") {
            if (value != "accuracy" && value != "speed") {
                throw std::invalid_argument("--mode mora biti accuracy ili speed.");
            }
            options.mode = value;
        } else if (name == "--input") {
            options.input = value;
        } else if (name == "--output") {
            options.output = value;
        } else if (name == "--k") {
            options.k = parse_number(name, value, 1, max_k);
        } else if (name == "--m") {
            options.m = parse_number(name, value, 1, max_size);
        } else if (name == "--width") {
            options.width = parse_width(value);
        } else if (name == "--depth") {
            options.depth = parse_number(name, value, 1, max_size);
        } else if (name == "--seed") {
            options.seed = parse_number(name, value, 0, max_seed);
        } else if (name == "--repeats") {
            options.repeats = parse_number(name, value, 1, 1000);
        } else {
            throw std::invalid_argument("Nepoznat argument " + name + ".");
        }
    }

    for (const std::string name : {"--mode", "--input", "--output", "--k"}) {
        if (!seen.contains(name)) {
            throw std::invalid_argument("Nedostaje obavezan argument " + name + ".");
        }
    }

    if (seen.contains("--repeats") && options.mode != "speed") {
        throw std::invalid_argument("--repeats vrijedi samo za --mode speed.");
    }
    if (!seen.contains("--m")) {
        options.m = candidates_per_k * options.k;
    }
    if (options.m < options.k) {
        throw std::invalid_argument("--m ne smije biti manji od --k.");
    }

    options.dataset = std::filesystem::path(options.input).stem().string();
    if (options.dataset.find_first_of(",\"") != std::string::npos) {
        throw std::invalid_argument("Ime ulazne datoteke ne smije sadrzavati zarez ni navodnik.");
    }
    return options;
}

struct AccuracyResult {
    std::uint64_t n_total = 0;
    std::size_t skipped_lines = 0;
    double epsilon = 0.0;
    double delta = 0.0;
    std::vector<KeyCounts> rows;
    std::vector<stream_hh::Candidate> top;
    ErrorMetrics errors;
    RecallMetrics recall;
    double oracle_recall = 0.0;
    std::uint64_t cms_bytes = 0;
    std::uint64_t candidates_bytes_lb = 0;
    std::uint64_t exact_bytes_lb = 0;
};

bool read_line(std::istream& input, std::string& line)
{
    if (!std::getline(input, line)) {
        return false;
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return true;
}

struct Stream {
    std::vector<std::string> keys;
    std::size_t skipped_lines = 0;
};

Stream read_stream(const std::string& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Ne mogu otvoriti ulaznu datoteku " + path + ".");
    }

    Stream stream;
    std::string key;
    std::size_t line_number = 0;
    while (read_line(input, key)) {
        ++line_number;
        if (key.empty()) {
            ++stream.skipped_lines;
            continue;
        }
        if (key.size() > max_key_length) {
            throw std::runtime_error("Linija " + std::to_string(line_number) +
                                     ": kljuc je duzi od " + std::to_string(max_key_length) +
                                     " bajtova.");
        }
        stream.keys.push_back(key);
    }
    if (input.bad()) {
        throw std::runtime_error("Greska pri citanju ulazne datoteke.");
    }
    if (stream.keys.empty()) {
        throw std::runtime_error("Ulazna datoteka nema nijedan kljuc.");
    }
    return stream;
}

AccuracyResult run_accuracy(const Options& options)
{
    const Stream stream = read_stream(options.input);

    stream_hh::HeavyHitters tracker{
        options.m, options.seed, options.width, options.depth, max_key_length};
    std::unordered_map<std::string, std::uint64_t> exact;
    for (const std::string& key : stream.keys) {
        tracker.process(key);
        ++exact[key];
    }

    AccuracyResult result;
    result.skipped_lines = stream.skipped_lines;

    for (const auto& [seen_key, count] : exact) {
        result.rows.push_back({seen_key, count, tracker.cms().estimate(seen_key)});
    }
    result.top = tracker.top_k(options.k);

    std::vector<std::string> top_keys;
    for (const stream_hh::Candidate& candidate : result.top) {
        top_keys.push_back(candidate.key);
    }
    std::vector<std::string> candidate_keys;
    for (const stream_hh::Candidate& candidate : tracker.heap().candidates()) {
        candidate_keys.push_back(candidate.key);
    }

    result.n_total = tracker.cms().total_count();
    result.epsilon = std::numbers::e / options.width;
    result.delta = std::exp(-static_cast<double>(options.depth));
    result.errors = error_metrics(result.rows, result.n_total, options.width, options.k);
    result.recall = recall_at_k(result.rows, top_keys, options.k);
    result.oracle_recall =
        recall_at_k(result.rows, oracle_top_k(result.rows, options.k), options.k).recall;
    result.cms_bytes = cms_bytes(options.width, options.depth, max_key_length);
    result.candidates_bytes_lb = candidates_bytes_lb(candidate_keys);
    result.exact_bytes_lb = exact_bytes_lb(result.rows);
    return result;
}

std::uint64_t exact_count(const std::vector<KeyCounts>& rows, const std::string& key)
{
    for (const KeyCounts& row : rows) {
        if (row.key == key) {
            return row.exact;
        }
    }
    return 0;
}

std::size_t exact_rank(const std::vector<KeyCounts>& rows, std::uint64_t exact)
{
    std::size_t rank = 1;
    for (const KeyCounts& row : rows) {
        if (row.exact > exact) {
            ++rank;
        }
    }
    return rank;
}

void print_top_k(const AccuracyResult& result)
{
    std::cout << "    #    procjena       tacno  tacni rang  pogodak  kljuc\n";
    for (std::size_t i = 0; i < result.top.size() && i < max_printed_rows; ++i) {
        const stream_hh::Candidate& candidate = result.top[i];
        const std::uint64_t exact = exact_count(result.rows, candidate.key);
        std::cout << std::setw(5) << i + 1
                  << std::setw(12) << candidate.priority
                  << std::setw(12) << exact
                  << std::setw(12) << exact_rank(result.rows, exact)
                  << std::setw(9) << (result.recall.is_hit[i] ? "da" : "ne")
                  << "  " << candidate.key << '\n';
    }
    if (result.top.size() > max_printed_rows) {
        std::cout << "  ... prikazano prvih " << max_printed_rows << " od "
                  << result.top.size() << '\n';
    }
}

void print_accuracy(const Options& options, const AccuracyResult& result)
{
    const double n_total = static_cast<double>(result.n_total);
    const double n_distinct = static_cast<double>(result.rows.size());
    const double over_bound =
        100.0 * static_cast<double>(result.errors.keys_over_error_bound) / n_distinct;

    std::cout << std::fixed << std::setprecision(4);

    std::cout << "=== Evaluacija tacnosti: " << options.dataset << " ===\n"
              << "Parametri: K=" << options.k << "  M=" << options.m << "  w=" << options.width
              << "  d=" << options.depth << "  seed=" << options.seed << '\n'
              << "Tok: N=" << result.n_total << "  razlicitih kljuceva=" << result.rows.size()
              << "  preskoceno praznih linija=" << result.skipped_lines << "\n\n";

    std::cout << "Greska CMS procjene\n"
              << "  prosjecna apsolutna:   " << result.errors.mean_absolute_error << '\n'
              << "  maksimalna apsolutna:  " << result.errors.max_absolute_error << '\n'
              << "  granica epsilon*N:     " << result.epsilon * n_total
              << "  (epsilon=" << result.epsilon << ", delta=" << result.delta << ")\n"
              << "  kljuceva iznad granice: " << result.errors.keys_over_error_bound
              << " (" << over_bound << " %)\n"
              << "Relativna greska teskih kljuceva (f >= f_K, ukupno " << result.errors.heavy_keys << ")\n"
              << "  prosjecna:  " << 100.0 * result.errors.mean_relative_error_heavy << " %\n"
              << "  maksimalna: " << 100.0 * result.errors.max_relative_error_heavy << " %\n\n";

    std::cout << "Top-K\n"
              << "  Recall@K:        " << result.recall.recall
              << "  (pogodaka " << result.recall.hits << " od " << result.recall.effective_k
              << ", promasaja " << result.recall.effective_k - result.recall.hits << ")\n"
              << "  Oracle Recall@K: " << result.oracle_recall << '\n';
    print_top_k(result);

    std::cout << "\nMemorija (analiticki)\n"
              << "  CMS:                         " << result.cms_bytes << " B\n"
              << "  kandidati, donja granica:    " << result.candidates_bytes_lb << " B\n"
              << "  egzaktno, donja granica:     " << result.exact_bytes_lb << " B\n";
}

double median(std::vector<double> values)
{
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;
    if (values.size() % 2 == 1) {
        return values[middle];
    }
    return (values[middle - 1] + values[middle]) / 2.0;
}

struct SpeedResult {
    std::size_t n_total = 0;
    double process_median_s = 0.0;
    double process_min_s = 0.0;
    double process_max_s = 0.0;
    double elements_per_second = 0.0;
    double top_k_median_s = 0.0;
};

SpeedResult run_speed(const Options& options)
{
    const Stream stream = read_stream(options.input);
    std::vector<double> process_times;
    std::vector<double> top_k_times;

    for (std::size_t i = 0; i < options.repeats; ++i) {
        stream_hh::HeavyHitters tracker{
            options.m, options.seed, options.width, options.depth, max_key_length};

        const auto start = std::chrono::steady_clock::now();
        for (const std::string& key : stream.keys) {
            tracker.process(key);
        }
        const auto processed = std::chrono::steady_clock::now();
        const auto top = tracker.top_k(options.k);
        const auto finished = std::chrono::steady_clock::now();

        process_times.push_back(std::chrono::duration<double>(processed - start).count());
        top_k_times.push_back(std::chrono::duration<double>(finished - processed).count());
    }

    SpeedResult result;
    result.n_total = stream.keys.size();
    result.process_median_s = median(process_times);
    result.process_min_s = *std::min_element(process_times.begin(), process_times.end());
    result.process_max_s = *std::max_element(process_times.begin(), process_times.end());
    result.elements_per_second = static_cast<double>(result.n_total) / result.process_median_s;
    result.top_k_median_s = median(top_k_times);
    return result;
}

void print_speed(const Options& options, const SpeedResult& result)
{
    std::cout << std::fixed << std::setprecision(6)
              << "=== Mjerenje brzine: " << options.dataset << " ===\n"
              << "Parametri: K=" << options.k << "  M=" << options.m << "  w=" << options.width
              << "  d=" << options.depth << "  seed=" << options.seed << '\n'
              << "Tok: N=" << result.n_total << "  ponavljanja=" << options.repeats
              << "  build=" << build_type << "\n\n"
              << "Obrada cijelog toka\n"
              << "  medijana:   " << result.process_median_s << " s\n"
              << "  najkrace:   " << result.process_min_s << " s\n"
              << "  najduze:    " << result.process_max_s << " s\n"
              << "  propusnost: " << std::setprecision(0) << result.elements_per_second
              << " elemenata/s\n"
              << "Jedan top_k, medijana: " << std::setprecision(9) << result.top_k_median_s
              << " s\n";
    if (build_type != "release") {
        std::cout << "UPOZORENJE: ovo nije Release build, brzina nije mjerodavna.\n";
    }
}

void prepare_csv(const std::string& path, const std::string& header)
{
    std::ofstream output(path, std::ios::binary | std::ios::app);
    if (!output) {
        throw std::runtime_error("Ne mogu otvoriti CSV datoteku " + path + ".");
    }
    output.close();

    std::ifstream input(path, std::ios::binary);
    std::string first_line;
    if (read_line(input, first_line) && first_line != header) {
        throw std::runtime_error("CSV datoteka " + path + " ima drugacije zaglavlje.");
    }
}

std::string accuracy_row(const Options& options, const AccuracyResult& result)
{
    std::ostringstream row;
    row << options.dataset << ',' << options.seed << ',' << options.k << ',' << options.m << ','
        << options.width << ',' << options.depth << ',' << max_key_length << ','
        << result.n_total << ',' << result.rows.size() << ','
        << std::format("{}", result.epsilon) << ','
        << std::format("{}", result.delta) << ','
        << std::format("{}", result.errors.mean_absolute_error) << ','
        << result.errors.max_absolute_error << ','
        << result.errors.keys_over_error_bound << ','
        << result.errors.heavy_keys << ','
        << std::format("{}", result.errors.mean_relative_error_heavy) << ','
        << std::format("{}", result.errors.max_relative_error_heavy) << ','
        << std::format("{}", result.recall.recall) << ','
        << std::format("{}", result.oracle_recall) << ','
        << result.cms_bytes << ',' << result.candidates_bytes_lb << ','
        << result.exact_bytes_lb;
    return row.str();
}

std::string speed_row(const Options& options, const SpeedResult& result)
{
    std::ostringstream row;
    row << options.dataset << ',' << options.seed << ',' << options.k << ',' << options.m << ','
        << options.width << ',' << options.depth << ',' << max_key_length << ','
        << result.n_total << ',' << options.repeats << ',' << build_type << ','
        << std::format("{}", result.process_median_s) << ','
        << std::format("{}", result.process_min_s) << ','
        << std::format("{}", result.process_max_s) << ','
        << std::format("{}", result.elements_per_second) << ','
        << std::format("{}", result.top_k_median_s);
    return row.str();
}

void append_csv_row(const std::string& path, const std::string& header, const std::string& row)
{
    const bool is_empty = std::filesystem::file_size(path) == 0;
    std::ofstream output(path, std::ios::binary | std::ios::app);
    if (is_empty) {
        output << header << '\n';
    }
    output << row << '\n';
    output.close();
    if (!output) {
        throw std::runtime_error("Upis u CSV datoteku " + path + " nije uspio.");
    }
}

} // namespace

int main(int argc, char* argv[])
{
    Options options;
    try {
        options = parse_options(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Greska: " << error.what() << '\n'
                  << "Upotreba: stream_hh_eval --mode accuracy|speed --input DATOTEKA --output CSV --k K\n"
                  << "          [--m M] [--width W] [--depth D] [--seed S] [--repeats R]\n";
        return 2;
    }

    try {
        if (options.mode == "accuracy") {
            prepare_csv(options.output, accuracy_header);
            const AccuracyResult result = run_accuracy(options);
            print_accuracy(options, result);
            append_csv_row(options.output, accuracy_header, accuracy_row(options, result));
        } else {
            prepare_csv(options.output, speed_header);
            const SpeedResult result = run_speed(options);
            print_speed(options, result);
            append_csv_row(options.output, speed_header, speed_row(options, result));
        }
        std::cout << "\nCSV: red dopisan u " << options.output << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Greska: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
