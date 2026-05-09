#include "apriori.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace fim {

namespace {

struct ItemsetHash {
    std::size_t operator()(const Itemset& v) const noexcept {
        // FNV-1a over the 32-bit item ids.
        std::size_t h = 1469598103934665603ULL;
        for (Item it : v) {
            h ^= static_cast<std::size_t>(it);
            h *= 1099511628211ULL;
        }
        return h;
    }
};

// Generate level-(k+1) candidates by joining pairs of level-k frequent
// itemsets that share the first k-1 items (Fk-1 x Fk-1 join). Then prune
// any candidate that has a (k)-subset not in `frequent_set`.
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
            // Join only if first k-1 items are equal AND last item of a < last item of b.
            // Since `prev` is sorted lexicographically, when prefixes diverge for j
            // we can break out of the inner loop.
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

            // Prune: every k-subset must be frequent.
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

// Test whether `cand` ⊆ `txn` (both sorted ascending).
inline bool subset_sorted(const Itemset& cand, const Transaction& txn) {
    std::size_t i = 0, j = 0;
    while (i < cand.size() && j < txn.size()) {
        if (cand[i] == txn[j]) { ++i; ++j; }
        else if (cand[i] < txn[j]) return false;
        else ++j;
    }
    return i == cand.size();
}

}  // namespace

AprioriResult apriori(const Database& db, double min_sup_ratio) {
    AprioriResult result;
    if (db.empty() || min_sup_ratio <= 0.0) return result;

    const std::size_t min_sup =
        static_cast<std::size_t>(std::ceil(min_sup_ratio * db.size()));

    // ----- Level 1: count individual items.
    std::unordered_map<Item, std::size_t> item_counts;
    for (const auto& txn : db) {
        for (Item it : txn) ++item_counts[it];
    }

    std::vector<Itemset> level;          // current Lk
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

    // ----- Levels 2..k.
    while (!level.empty()) {
        auto candidates = generate_candidates(level, level_set);
        if (candidates.empty()) break;

        result.total_candidates += candidates.size();

        std::unordered_map<Itemset, std::size_t, ItemsetHash> counts;
        counts.reserve(candidates.size() * 2);
        for (auto& c : candidates) counts.emplace(std::move(c), 0);

        // One full DB scan per level.
        for (const auto& txn : db) {
            for (auto& [c, cnt] : counts) {
                if (c.size() <= txn.size() && subset_sorted(c, txn)) ++cnt;
            }
        }

        std::vector<Itemset> next;
        std::unordered_map<Itemset, std::size_t, ItemsetHash> next_set;
        for (auto& [c, cnt] : counts) {
            if (cnt >= min_sup) {
                next.push_back(c);
                next_set.emplace(c, cnt);
                result.frequent.push_back({c, cnt});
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
