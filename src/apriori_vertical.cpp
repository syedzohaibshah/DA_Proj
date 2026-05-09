#include "apriori_vertical.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace fim {

namespace {

using Tid = uint32_t;
using TidList = std::vector<Tid>;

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

// Sorted-merge intersection of two ascending tid lists.
inline std::size_t intersect_size(const TidList& a, const TidList& b, TidList& out) {
    out.clear();
    out.reserve(std::min(a.size(), b.size()));
    std::size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i] == b[j]) { out.push_back(a[i]); ++i; ++j; }
        else if (a[i] < b[j]) ++i;
        else ++j;
    }
    return out.size();
}

}  // namespace

// Apriori with vertical tid-list support counting.
// At each level k>=2, the tid-list of a candidate is computed as the
// intersection of the tid-lists of two parent frequent k-1 itemsets that
// share their (k-2)-prefix. This eliminates the per-level full DB scan.
AprioriResult apriori_vertical(const Database& db, double min_sup_ratio) {
    AprioriResult result;
    if (db.empty() || min_sup_ratio <= 0.0) return result;

    const std::size_t min_sup =
        static_cast<std::size_t>(std::ceil(min_sup_ratio * db.size()));

    // ----- Build vertical tid-lists for L1.
    std::unordered_map<Item, TidList> item_tids;
    for (Tid t = 0; t < db.size(); ++t) {
        for (Item it : db[t]) item_tids[it].push_back(t);
    }

    struct LevelEntry {
        Itemset items;
        TidList tids;
    };
    std::vector<LevelEntry> level;
    std::unordered_map<Itemset, std::size_t, ItemsetHash> level_index;

    for (auto& [item, tids] : item_tids) {
        result.total_candidates += 1;
        if (tids.size() >= min_sup) {
            Itemset s = {item};
            result.frequent.push_back({s, tids.size()});
            level.push_back({s, std::move(tids)});
        }
    }
    std::sort(level.begin(), level.end(),
              [](const LevelEntry& a, const LevelEntry& b) { return a.items < b.items; });
    for (std::size_t i = 0; i < level.size(); ++i) level_index[level[i].items] = i;
    result.max_level = level.empty() ? 0 : 1;

    // ----- Levels 2..k via tid-list intersection.
    while (!level.empty()) {
        std::vector<LevelEntry> next;
        const std::size_t n = level.size();
        const std::size_t k = level.front().items.size();
        TidList scratch;

        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = i + 1; j < n; ++j) {
                const auto& a = level[i].items;
                const auto& b = level[j].items;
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

                // Apriori-prune: every k-subset must be frequent.
                bool keep = true;
                if (k >= 2) {
                    Itemset sub(k);
                    for (std::size_t skip = 0; skip < cand.size(); ++skip) {
                        std::size_t pos = 0;
                        for (std::size_t t = 0; t < cand.size(); ++t) {
                            if (t == skip) continue;
                            sub[pos++] = cand[t];
                        }
                        if (level_index.find(sub) == level_index.end()) { keep = false; break; }
                    }
                }
                if (!keep) continue;

                result.total_candidates += 1;
                std::size_t sup = intersect_size(level[i].tids, level[j].tids, scratch);
                if (sup >= min_sup) {
                    LevelEntry e;
                    e.items = std::move(cand);
                    e.tids = scratch;  // copy out of scratch
                    result.frequent.push_back({e.items, sup});
                    next.push_back(std::move(e));
                }
            }
        }

        if (next.empty()) break;
        std::sort(next.begin(), next.end(),
                  [](const LevelEntry& a, const LevelEntry& b) { return a.items < b.items; });
        level = std::move(next);
        level_index.clear();
        for (std::size_t i = 0; i < level.size(); ++i) level_index[level[i].items] = i;
        result.max_level = level.front().items.size();
    }

    return result;
}

}  // namespace fim
