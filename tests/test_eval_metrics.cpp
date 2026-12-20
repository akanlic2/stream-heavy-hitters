#include "eval_metrics.hpp"

#include <cmath>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace stream_hh::evaluation;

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

bool close(double a, double b)
{
    return std::abs(a - b) < 1e-12;
}

void test_recall_ties()
{
    const std::vector<KeyCounts> rows{
        {"a", 10, 10}, {"b", 5, 5}, {"c", 5, 5}, {"d", 5, 5}, {"e", 1, 1}};

    require(recall_at_k(rows, {"a", "b"}, 2).recall == 1.0, "a and b form a valid Top-2");
    require(recall_at_k(rows, {"a", "c"}, 2).recall == 1.0, "a and c form a valid Top-2");
    require(recall_at_k(rows, {"c", "a"}, 2).recall == 1.0, "order must not affect recall");

    const RecallMetrics two_tied = recall_at_k(rows, {"c", "d"}, 2);
    require(two_tied.hits == 1 && two_tied.recall == 0.5, "only one tied key may be a hit");
    require(two_tied.is_hit == std::vector<bool>{true, false}, "the first tied key is the hit");

    const RecallMetrics miss = recall_at_k(rows, {"a", "e"}, 2);
    require(miss.recall == 0.5, "e is not in any valid Top-2");
    require(miss.is_hit == std::vector<bool>{true, false}, "e must be marked as a miss");
}

void test_recall_boundaries()
{
    const std::vector<KeyCounts> equal{{"a", 3, 3}, {"b", 3, 3}, {"c", 3, 3}, {"d", 3, 3}};
    require(recall_at_k(equal, {"b", "d"}, 2).recall == 1.0, "any two equal keys are valid");

    const std::vector<KeyCounts> two_keys{{"a", 4, 4}, {"b", 1, 1}};
    const RecallMetrics small = recall_at_k(two_keys, {"a", "b"}, 5);
    require(small.effective_k == 2 && small.recall == 1.0, "k is limited by distinct keys");

    const RecallMetrics none = recall_at_k(two_keys, {}, 1);
    require(none.recall == 0.0 && none.is_hit.empty(), "empty result has zero recall");
    require(recall_at_k(two_keys, {"unknown"}, 1).recall == 0.0, "unknown key is a miss");
}

void test_error_metrics()
{
    const std::vector<KeyCounts> rows{{"a", 10, 10}, {"b", 5, 7}, {"c", 5, 9}, {"d", 1, 3}};
    const ErrorMetrics metrics = error_metrics(rows, 21, 257, 2);

    require(close(metrics.mean_absolute_error, 2.0), "wrong mean absolute error");
    require(metrics.max_absolute_error == 4, "wrong max absolute error");
    require(metrics.heavy_keys == 3, "all keys tied at f_K are heavy");
    require(close(metrics.mean_relative_error_heavy, 0.4), "wrong mean relative error");
    require(close(metrics.max_relative_error_heavy, 0.8), "wrong max relative error");
}

void test_error_bound()
{
    const std::vector<KeyCounts> rows{{"a", 600, 610}, {"b", 400, 411}};
    require(error_metrics(rows, 1000, 257, 1).keys_over_error_bound == 1,
            "only the error of 11 exceeds the bound of about 10.58");
}

void test_oracle_top_k()
{
    const std::vector<KeyCounts> rows{{"b", 5, 5}, {"c", 1, 6}, {"a", 10, 10}};
    const std::vector<std::string> oracle = oracle_top_k(rows, 2);
    require(oracle == std::vector<std::string>{"a", "c"}, "oracle must rank by estimate");
    require(recall_at_k(rows, oracle, 2).recall == 0.5, "oracle recall must show the CMS error");

    const std::vector<KeyCounts> tied{{"b", 3, 3}, {"a", 3, 3}};
    require(oracle_top_k(tied, 1) == std::vector<std::string>{"a"}, "ties are ordered by key");
    require(oracle_top_k(tied, 5).size() == 2, "oracle is limited by distinct keys");
}

void test_memory()
{
    require(cms_bytes(257, 5, 256) == 15'400, "wrong CMS size");
    require(candidates_bytes_lb({"ab", "cde"}) == 2 * 5 + 2 * (8 + sizeof(std::size_t)),
            "wrong candidate size");
    require(exact_bytes_lb({{"ab", 1, 1}, {"cde", 1, 1}}) == 5 + 2 * 8, "wrong exact size");
}

void test_invalid_input()
{
    const std::vector<KeyCounts> rows{{"a", 2, 2}};

    require_throws<std::invalid_argument>([] { (void)error_metrics({}, 1, 257, 1); },
                                          "error_metrics must reject empty input");
    require_throws<std::invalid_argument>([&] { (void)error_metrics(rows, 2, 257, 0); },
                                          "error_metrics must reject k = 0");
    require_throws<std::invalid_argument>([] { (void)recall_at_k({}, {}, 1); },
                                          "recall_at_k must reject empty input");
    require_throws<std::invalid_argument>([&] { (void)recall_at_k(rows, {}, 0); },
                                          "recall_at_k must reject k = 0");
    require_throws<std::invalid_argument>([&] { (void)recall_at_k(rows, {"a", "b"}, 1); },
                                          "recall_at_k must reject more than k keys");
    require_throws<std::invalid_argument>([] { (void)oracle_top_k({}, 1); },
                                          "oracle_top_k must reject empty input");
    require_throws<std::invalid_argument>([&] { (void)oracle_top_k(rows, 0); },
                                          "oracle_top_k must reject k = 0");
    require_throws<std::invalid_argument>([] { (void)error_metrics({{"a", 0, 1}}, 1, 257, 1); },
                                          "a seen key must have positive frequency");
    require_throws<std::logic_error>([] { (void)error_metrics({{"a", 2, 1}}, 2, 257, 1); },
                                     "underestimate must be reported");
    require_throws<std::logic_error>([] { (void)error_metrics({{"a", 2, 3}}, 2, 257, 1); },
                                     "estimate above N must be reported");
}

} // namespace

int main()
{
    try {
        test_recall_ties();
        test_recall_boundaries();
        test_error_metrics();
        test_error_bound();
        test_oracle_top_k();
        test_memory();
        test_invalid_input();
    } catch (const std::exception& error) {
        std::cerr << "Test failed: " << error.what() << '\n';
        return 1;
    }
    std::cout << "All evaluation metric tests passed.\n";
    return 0;
}
