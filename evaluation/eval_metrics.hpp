#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace stream_hh::evaluation {

struct KeyCounts {
    std::string key;
    std::uint64_t exact = 0;
    std::uint64_t estimate = 0;
};

struct ErrorMetrics {
    double mean_absolute_error = 0.0;
    std::uint64_t max_absolute_error = 0;
    std::size_t keys_over_error_bound = 0;
    std::size_t heavy_keys = 0;
    double mean_relative_error_heavy = 0.0;
    double max_relative_error_heavy = 0.0;
};

struct RecallMetrics {
    std::size_t effective_k = 0;
    std::size_t hits = 0;
    double recall = 0.0;
    std::vector<bool> is_hit;
};

[[nodiscard]] ErrorMetrics error_metrics(const std::vector<KeyCounts>& rows,
                                         std::uint64_t n_total,
                                         std::uint32_t width,
                                         std::size_t k);

[[nodiscard]] RecallMetrics recall_at_k(const std::vector<KeyCounts>& rows,
                                        const std::vector<std::string>& returned,
                                        std::size_t k);

[[nodiscard]] std::vector<std::string> oracle_top_k(const std::vector<KeyCounts>& rows,
                                                    std::size_t k);

[[nodiscard]] std::uint64_t cms_bytes(std::uint32_t width,
                                      std::size_t depth,
                                      std::size_t max_key_length);

[[nodiscard]] std::uint64_t candidates_bytes_lb(const std::vector<std::string>& candidate_keys);

[[nodiscard]] std::uint64_t exact_bytes_lb(const std::vector<KeyCounts>& rows);

} // namespace stream_hh::evaluation
