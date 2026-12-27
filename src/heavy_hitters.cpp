#include "stream_hh/heavy_hitters.hpp"

#include <algorithm>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace stream_hh {

CandidateHeap::CandidateHeap(std::size_t capacity)
    : capacity_(capacity)
{
    if (capacity == 0) {
        throw std::invalid_argument("Heap capacity must be at least one.");
    }
    heap_.reserve(capacity);
    positions_.reserve(capacity);
}

bool CandidateHeap::less(const Candidate& a, const Candidate& b)
{
    if (a.priority != b.priority) {
        return a.priority < b.priority;
    }
    return a.key < b.key;
}

void CandidateHeap::swap_nodes(std::size_t i, std::size_t j)
{
    std::swap(heap_[i], heap_[j]);
    positions_[heap_[i].key] = i;
    positions_[heap_[j].key] = j;
}

void CandidateHeap::sift_up(std::size_t index)
{
    while (index > 0) {
        const std::size_t parent = (index - 1) / 2;
        if (!less(heap_[index], heap_[parent])) {
            break;
        }
        swap_nodes(index, parent);
        index = parent;
    }
}

void CandidateHeap::sift_down(std::size_t index)
{
    const std::size_t n = heap_.size();
    while (true) {
        const std::size_t left = 2 * index + 1;
        const std::size_t right = left + 1;
        std::size_t smallest = index;
        if (left < n && less(heap_[left], heap_[smallest])) {
            smallest = left;
        }
        if (right < n && less(heap_[right], heap_[smallest])) {
            smallest = right;
        }
        if (smallest == index) {
            break;
        }
        swap_nodes(index, smallest);
        index = smallest;
    }
}

void CandidateHeap::insert(std::string key, std::uint64_t priority)
{
    if (positions_.contains(key)) {
        throw std::invalid_argument("Candidate already exists.");
    }
    if (heap_.size() >= capacity_) {
        throw std::length_error("Candidate heap is full.");
    }
    const std::size_t index = heap_.size();
    heap_.push_back(Candidate{key, priority});
    try {
        positions_.emplace(std::move(key), index);
    } catch (...) {
        heap_.pop_back(); // vrati stanje ako mapa ne uspije
        throw;
    }
    sift_up(index);
}

bool CandidateHeap::try_increase_priority(std::string_view key, std::uint64_t new_priority)
{
    const auto it = positions_.find(key);
    if (it == positions_.end()) {
        return false;
    }
    const std::size_t index = it->second;
    if (new_priority < heap_[index].priority) {
        throw std::invalid_argument("Priority may only increase.");
    }
    heap_[index].priority = new_priority;
    sift_down(index); // veći prioritet znači kretanje prema listovima
    return true;
}

void CandidateHeap::increase_priority(std::string_view key, std::uint64_t new_priority)
{
    if (!try_increase_priority(key, new_priority)) {
        throw std::out_of_range("Candidate does not exist.");
    }
}

// replace_min se oslanja na to da premještanje kandidata ne baca izuzetak.
static_assert(std::is_nothrow_move_assignable_v<Candidate>);

void CandidateHeap::replace_min(std::string key, std::uint64_t priority)
{
    if (heap_.empty()) {
        throw std::logic_error("Candidate heap is empty.");
    }
    if (positions_.contains(key)) {
        throw std::invalid_argument("Candidate already exists.");
    }
    // Prva dva koraka alociraju memoriju i mogu baciti izuzetak, pa idu prije
    // bilo kakve izmjene: ako bace, mapa i vektor ostaju kao prije poziva.
    Candidate replacement{key, priority};
    positions_.emplace(std::move(key), 0);
    positions_.erase(heap_[0].key);
    heap_[0] = std::move(replacement);
    sift_down(0);
}

const Candidate& CandidateHeap::min() const
{
    if (heap_.empty()) {
        throw std::logic_error("Candidate heap is empty.");
    }
    return heap_[0];
}

bool CandidateHeap::contains(std::string_view key) const
{
    return positions_.contains(key);
}

std::size_t CandidateHeap::size() const noexcept { return heap_.size(); }
std::size_t CandidateHeap::capacity() const noexcept { return capacity_; }
bool CandidateHeap::full() const noexcept { return heap_.size() >= capacity_; }
const std::vector<Candidate>& CandidateHeap::candidates() const noexcept { return heap_; }

bool CandidateHeap::check_invariants() const
{
    if (heap_.size() > capacity_ || positions_.size() != heap_.size()) {
        return false;
    }
    for (std::size_t i = 0; i < heap_.size(); ++i) {
        const auto it = positions_.find(heap_[i].key);
        if (it == positions_.end() || it->second != i) {
            return false;
        }
        if (i > 0 && less(heap_[i], heap_[(i - 1) / 2])) {
            return false;
        }
    }
    return true;
}

HeavyHitters::HeavyHitters(std::size_t max_candidates,
                           std::uint64_t seed,
                           std::uint32_t width,
                           std::size_t depth,
                           std::size_t max_key_length)
    : cms_(seed, width, depth, max_key_length)
    , heap_(max_candidates)
{
}

void HeavyHitters::process(std::string_view key)
{
    // Ako baci (predug ključ, overflow), CMS i heap ostaju nepromijenjeni.
    const std::uint64_t estimate = cms_.update(key);

    if (heap_.try_increase_priority(key, estimate)) {
        return;
    }
    if (!heap_.full()) {
        heap_.insert(std::string{key}, estimate);
    } else if (estimate > heap_.min().priority) {
        heap_.replace_min(std::string{key}, estimate);
    }
}

std::vector<Candidate> HeavyHitters::top_k(std::size_t k) const
{
    if (k > heap_.capacity()) {
        throw std::invalid_argument("k must not exceed the candidate capacity.");
    }
    if (k == 0) {
        return {};
    }
    std::vector<Candidate> result = heap_.candidates(); // kopija
    for (auto& candidate : result) {
        candidate.priority = cms_.estimate(candidate.key);
    }
    std::sort(result.begin(), result.end(), [](const Candidate& a, const Candidate& b) {
        if (a.priority != b.priority) {
            return a.priority > b.priority;
        }
        return a.key < b.key;
    });
    if (result.size() > k) {
        result.resize(k);
    }
    return result;
}

const CountMinSketch& HeavyHitters::cms() const noexcept { return cms_; }
const CandidateHeap& HeavyHitters::heap() const noexcept { return heap_; }

} // namespace stream_hh
