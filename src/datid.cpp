#include "datid.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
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

// Fk-1 x Fk-1 join + subset pruning — identical to classical Apriori.
std::vector<Itemset> generate_candidates(
    const std::vector<Itemset>& prev,
    const std::unordered_map<Itemset, std::size_t, ItemsetHash>& prev_set)
{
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
            cand[k]     = b[k - 1];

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

inline bool subset_sorted(const Itemset& cand, const Transaction& txn) {
    std::size_t i = 0, j = 0;
    while (i < cand.size() && j < txn.size()) {
        if      (cand[i] == txn[j]) { ++i; ++j; }
        else if (cand[i]  < txn[j]) return false;
        else                         ++j;
    }
    return i == cand.size();
}

}  // namespace

// ---------------------------------------------------------------------------
// DATID — Algorithm 2 from Fernandez-Basso et al. (2024), sequential edition
// ---------------------------------------------------------------------------
AprioriResult datid(const Database& db, double min_sup_ratio) {
    AprioriResult result;
    if (db.empty() || min_sup_ratio <= 0.0) return result;

    const std::size_t min_sup =
        static_cast<std::size_t>(std::ceil(min_sup_ratio * db.size()));

    // ------------------------------------------------------------------
    // Phase 1: FreqItems — count every item, build DicFreqItemset.
    // ------------------------------------------------------------------
    std::unordered_map<Item, std::size_t> item_counts;
    item_counts.reserve(1024);
    for (const auto& txn : db)
        for (Item it : txn) ++item_counts[it];

    std::unordered_set<Item> freq_item_set;
    freq_item_set.reserve(item_counts.size());

    std::vector<Itemset> level;
    std::unordered_map<Itemset, std::size_t, ItemsetHash> level_set;

    for (const auto& [item, c] : item_counts) {
        result.total_candidates += 1;
        if (c >= min_sup) {
            freq_item_set.insert(item);
            Itemset s = {item};
            level.push_back(s);
            level_set.emplace(s, c);
            result.frequent.push_back({s, c});
        }
    }
    std::sort(level.begin(), level.end());
    result.max_level = level.empty() ? 0 : 1;

    if (level.empty()) return result;

    // ------------------------------------------------------------------
    // DATID Phase 1 end (line 10 of Algorithm 2):
    // Build ArrayData — each transaction stripped of infrequent items.
    // Transactions remain sorted by item ID (preserved from load_fimi).
    // In the paper this is done in Spark via Map(Remove) + Map(Sort);
    // here we do it with a single filter pass.
    // ------------------------------------------------------------------
    Database array_data;
    array_data.reserve(db.size());
    for (const auto& txn : db) {
        Transaction filtered;
        filtered.reserve(txn.size());
        for (Item it : txn)
            if (freq_item_set.count(it)) filtered.push_back(it);
        if (!filtered.empty())
            array_data.push_back(std::move(filtered));
    }

    // ------------------------------------------------------------------
    // Phase 2: Candidate generation — same join/prune as Apriori,
    // but support is counted over ArrayData instead of the full DB.
    // ------------------------------------------------------------------
    while (!level.empty()) {
        auto candidates = generate_candidates(level, level_set);
        if (candidates.empty()) break;

        result.total_candidates += candidates.size();

        std::unordered_map<Itemset, std::size_t, ItemsetHash> counts;
        counts.reserve(candidates.size() * 2);
        for (auto& c : candidates) counts.emplace(std::move(c), 0);

        for (const auto& txn : array_data) {          // <-- ArrayData, not db
            for (auto& [c, cnt] : counts)
                if (c.size() <= txn.size() && subset_sorted(c, txn)) ++cnt;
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

        level     = std::move(next);
        level_set = std::move(next_set);
        if (!level.empty()) result.max_level = level.front().size();
    }

    return result;
}

}  // namespace fim
