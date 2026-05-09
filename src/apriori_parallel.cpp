#include "apriori_parallel.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

namespace fim {

namespace {

struct ItemsetHash {
    std::size_t operator()(const Itemset& v) const noexcept {
        std::size_t h = 1469598103934665603ULL;
        for (Item it : v) {
            h ^= static_cast<std::size_t>(it);
            h *= 1099511628211ULL;
        }
        return h;
    }
};

inline bool subset_sorted(const Itemset& cand, const Transaction& txn) {
    std::size_t i = 0, j = 0;
    while (i < cand.size() && j < txn.size()) {
        if (cand[i] == txn[j]) { ++i; ++j; }
        else if (cand[i] < txn[j]) return false;
        else ++j;
    }
    return i == cand.size();
}

std::vector<Itemset> generate_candidates(const std::vector<Itemset>& prev,
                                         const std::unordered_map<Itemset, std::size_t,
                                                                  ItemsetHash>& prev_set) {
    std::vector<Itemset> out;
    const std::size_t n = prev.size();
    if (n < 2) return out;
    const std::size_t k = prev.front().size();

    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = i + 1; j < n; ++j) {
            const auto& a = prev[i];
            const auto& b = prev[j];
            bool prefix_eq = true;
            for (std::size_t t = 0; t + 1 < k; ++t) {
                if (a[t] != b[t]) { prefix_eq = false; break; }
            }
            if (!prefix_eq) break;
            if (a[k - 1] >= b[k - 1]) continue;

            Itemset cand(k + 1);
            for (std::size_t t = 0; t + 1 < k; ++t) cand[t] = a[t];
            cand[k - 1] = a[k - 1];
            cand[k] = b[k - 1];

            bool keep = true;
            Itemset sub(k);
            for (std::size_t skip = 0; skip < cand.size(); ++skip) {
                std::size_t pos = 0;
                for (std::size_t t = 0; t < cand.size(); ++t) {
                    if (t == skip) continue;
                    sub[pos++] = cand[t];
                }
                if (prev_set.find(sub) == prev_set.end()) { keep = false; break; }
            }
            if (keep) out.push_back(std::move(cand));
        }
    }
    return out;
}

// Count support for a slice [cand_begin, cand_end) of candidates over the
// full (read-only) database. Results written into `counts[cand_begin..]`.
void count_slice(const Database& db,
                 const std::vector<Itemset>& candidates,
                 std::vector<std::size_t>& counts,
                 std::size_t cand_begin,
                 std::size_t cand_end) {
    for (const auto& txn : db) {
        for (std::size_t ci = cand_begin; ci < cand_end; ++ci) {
            if (candidates[ci].size() <= txn.size() &&
                subset_sorted(candidates[ci], txn)) {
                ++counts[ci];
            }
        }
    }
}

}  // namespace

AprioriResult apriori_parallel(const Database& db, double min_sup_ratio,
                               unsigned num_threads) {
    AprioriResult result;
    if (db.empty() || min_sup_ratio <= 0.0) return result;

    const std::size_t min_sup =
        static_cast<std::size_t>(std::ceil(min_sup_ratio * db.size()));

    if (num_threads == 0) {
        num_threads = std::thread::hardware_concurrency();
        if (num_threads == 0) num_threads = 4;
    }

    // ----- Level 1: count individual items (single-threaded; trivial).
    std::unordered_map<Item, std::size_t> item_counts;
    for (const auto& txn : db) {
        for (Item it : txn) ++item_counts[it];
    }

    std::vector<Itemset> level;
    std::unordered_map<Itemset, std::size_t, ItemsetHash> level_set;

    for (const auto& [item, c] : item_counts) {
        result.total_candidates += 1;
        if (c >= min_sup) {
            Itemset s = {item};
            level.push_back(s);
            level_set.emplace(s, c);
            result.frequent.push_back({s, c});
        }
    }
    std::sort(level.begin(), level.end());
    result.max_level = level.empty() ? 0 : 1;

    // ----- Levels 2..k: parallel candidate counting.
    while (!level.empty()) {
        auto candidates = generate_candidates(level, level_set);
        if (candidates.empty()) break;

        result.total_candidates += candidates.size();
        std::vector<std::size_t> counts(candidates.size(), 0);

        // Partition candidates across threads.
        const std::size_t nc = candidates.size();
        const std::size_t nt = std::min(static_cast<std::size_t>(num_threads), nc);
        std::vector<std::thread> workers;
        workers.reserve(nt);

        const std::size_t slice = (nc + nt - 1) / nt;
        for (std::size_t t = 0; t < nt; ++t) {
            std::size_t beg = t * slice;
            std::size_t end = std::min(beg + slice, nc);
            if (beg >= nc) break;
            workers.emplace_back(count_slice,
                                 std::cref(db),
                                 std::cref(candidates),
                                 std::ref(counts),
                                 beg, end);
        }
        for (auto& w : workers) w.join();

        std::vector<Itemset> next;
        std::unordered_map<Itemset, std::size_t, ItemsetHash> next_set;
        for (std::size_t ci = 0; ci < nc; ++ci) {
            if (counts[ci] >= min_sup) {
                next.push_back(candidates[ci]);
                next_set.emplace(candidates[ci], counts[ci]);
                result.frequent.push_back({candidates[ci], counts[ci]});
            }
        }
        std::sort(next.begin(), next.end());
        level = std::move(next);
        level_set = std::move(next_set);
        if (!level.empty()) result.max_level = level.front().size();
    }

    return result;
}

}  // namespace fim
