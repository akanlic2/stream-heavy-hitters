#include "eval_metrics.hpp"

#include <algorithm>
#include <functional>
#include <numbers>
#include <stdexcept>
#include <unordered_map>

namespace stream_hh::evaluation {

namespace {

void require_valid_input(const std::vector<KeyCounts>& rows, std::size_t k)
{
    if (rows.empty()) {
        throw std::invalid_argument("Metrics require at least one key.");
    }
    if (k == 0) {
        throw std::invalid_argument("k must be at least 1.");
    }
}

std::uint64_t kth_largest_frequency(const std::vector<KeyCounts>& rows, std::size_t k)
{
    std::vector<std::uint64_t> frequencies;
    for (const KeyCounts& row : rows) {
        frequencies.push_back(row.exact);
    }
    std::sort(frequencies.begin(), frequencies.end(), std::greater<>{});
    return frequencies[k - 1];
}

} // namespace

ErrorMetrics error_metrics(const std::vector<KeyCounts>& rows,
                           std::uint64_t n_total,
                           std::uint32_t width,
                           std::size_t k)
{
    require_valid_input(rows, k);
    const std::uint64_t threshold = kth_largest_frequency(rows, std::min(k, rows.size()));

    ErrorMetrics result;
    std::uint64_t error_sum = 0;
    double relative_error_sum = 0.0;

    for (const KeyCounts& row : rows) {
        if (row.exact == 0) {
            throw std::invalid_argument("Every key must occur at least once.");
        }
        if (row.estimate < row.exact || row.estimate > n_total) {
            throw std::logic_error("CMS estimate is outside its possible range.");
        }
        const std::uint64_t error = row.estimate - row.exact;
        error_sum += error;
        result.max_absolute_error = std::max(result.max_absolute_error, error);

        // CMS granica: error > epsilon * N, gdje je epsilon = e / w.
        if (static_cast<double>(error) * width > std::numbers::e * static_cast<double>(n_total)) {
            ++result.keys_over_error_bound;
        }

        if (row.exact >= threshold) {
            const double relative_error =
                static_cast<double>(error) / static_cast<double>(row.exact);
            ++result.heavy_keys;
            relative_error_sum += relative_error;
            result.max_relative_error_heavy =
                std::max(result.max_relative_error_heavy, relative_error);
        }
    }

    result.mean_absolute_error = static_cast<double>(error_sum) / static_cast<double>(rows.size());
    result.mean_relative_error_heavy =
        relative_error_sum / static_cast<double>(result.heavy_keys);
    return result;
}

// G: ključevi s f > f_K, E: ključevi s f = f_K, R: vraćeni ključevi.
// hits = |R ∩ G| + min(|R ∩ E|, K - |G|), recall = hits / K.
// Ako ima manje od K različitih ključeva, K je njihov broj.
RecallMetrics recall_at_k(const std::vector<KeyCounts>& rows,
                          const std::vector<std::string>& returned,
                          std::size_t k)
{
    require_valid_input(rows, k);
    if (returned.size() > k) {
        throw std::invalid_argument("More than k keys were returned.");
    }

    RecallMetrics result;
    result.effective_k = std::min(k, rows.size());
    const std::uint64_t threshold = kth_largest_frequency(rows, result.effective_k);

    std::size_t places_for_tied = result.effective_k;
    std::unordered_map<std::string, std::uint64_t> exact_counts;
    for (const KeyCounts& row : rows) {
        exact_counts[row.key] = row.exact;
        if (row.exact > threshold) {
            --places_for_tied;
        }
    }

    for (const std::string& key : returned) {
        const auto found = exact_counts.find(key);
        const std::uint64_t exact = found == exact_counts.end() ? 0 : found->second;

        bool hit = false;
        if (exact > threshold) {
            hit = true;
        } else if (exact == threshold && places_for_tied > 0) {
            hit = true;
            --places_for_tied;
        }
        result.is_hit.push_back(hit);
        if (hit) {
            ++result.hits;
        }
    }

    result.recall = static_cast<double>(result.hits) / static_cast<double>(result.effective_k);
    return result;
}

std::vector<std::string> oracle_top_k(const std::vector<KeyCounts>& rows, std::size_t k)
{
    require_valid_input(rows, k);

    std::vector<KeyCounts> sorted = rows;
    std::sort(sorted.begin(), sorted.end(), [](const KeyCounts& a, const KeyCounts& b) {
        if (a.estimate != b.estimate) {
            return a.estimate > b.estimate;
        }
        return a.key < b.key;
    });

    std::vector<std::string> result;
    for (std::size_t i = 0; i < std::min(k, sorted.size()); ++i) {
        result.push_back(sorted[i].key);
    }
    return result;
}

// 8 * d * w bajtova za brojače i 4 * d * L bajtova za koeficijente.
std::uint64_t cms_bytes(std::uint32_t width, std::size_t depth, std::size_t max_key_length)
{
    const std::uint64_t counters = std::uint64_t{depth} * width * sizeof(std::uint64_t);
    const std::uint64_t coefficients =
        std::uint64_t{depth} * max_key_length * sizeof(std::uint32_t);
    return counters + coefficients;
}

// Ključ se računa dvaput jer ga čuvaju i heap i mapa.
std::uint64_t candidates_bytes_lb(const std::vector<std::string>& candidate_keys)
{
    std::uint64_t bytes = 0;
    for (const std::string& key : candidate_keys) {
        bytes += 2 * key.size() + sizeof(std::uint64_t) + sizeof(std::size_t);
    }
    return bytes;
}

std::uint64_t exact_bytes_lb(const std::vector<KeyCounts>& rows)
{
    std::uint64_t bytes = 0;
    for (const KeyCounts& row : rows) {
        bytes += row.key.size() + sizeof(std::uint64_t);
    }
    return bytes;
}

} // namespace stream_hh::evaluation
