#include "niv_apriori.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace fim {

// NIV-Apriori: Apriori extended with Kulczynski null-invariant correlation
// filtering. After each level's support-frequent itemsets are identified,
// every k-itemset with any pairwise Kulczynski score below `kulc_threshold`
// is dropped. Only the surviving set seeds the next-level join. This shrinks
// the candidate space for large k and yields only strongly correlated patterns.
//
// Kulczynski measure for items A, B:
//   Kulc(A,B) = 0.5 * (P(A|B) + P(B|A))
//             = 0.5 * (sup(AB)/sup(B) + sup(AB)/sup(A))
// Values in [0,1]; 1 = perfect co-occurrence, 0 = completely independent.
//
// Reference: H. A. Duy, B. T. Vinh, P. D. Hung,
// "An Improved Apriori Algorithm for Interestingness of Association Rules:
//  A Case Study on the Mushroom Dataset", ICICT 2023, Springer, pp. 255-267.
// DOI: 10.1007/978-981-99-3091-3_20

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

// Minimum pairwise Kulczynski over all pairs in itemset.
// `sup_map` maps single items to their support count.
double min_pairwise_kulc(const Itemset& itemset,
                         std::size_t itemset_sup,
                         const std::unordered_map<Item, std::size_t>& item_sup,
                         std::size_t db_size) {
    (void)db_size;
    double min_kulc = 1.0;
    for (std::size_t i = 0; i < itemset.size(); ++i) {
        for (std::size_t j = i + 1; j < itemset.size(); ++j) {
            auto it_i = item_sup.find(itemset[i]);
            auto it_j = item_sup.find(itemset[j]);
            if (it_i == item_sup.end() || it_j == item_sup.end()) return 0.0;
            double sup_a = static_cast<double>(it_i->second);
            double sup_b = static_cast<double>(it_j->second);
            double sup_ab = static_cast<double>(itemset_sup);
            double kulc = 0.5 * (sup_ab / sup_a + sup_ab / sup_b);
            if (kulc < min_kulc) min_kulc = kulc;
        }
    }
    return min_kulc;
}

}  // namespace

AprioriResult niv_apriori(const Database& db,
                          double min_sup_ratio,
                          double kulc_threshold) {
    AprioriResult result;
    if (db.empty() || min_sup_ratio <= 0.0) return result;

    const std::size_t db_size = db.size();
    const std::size_t min_sup =
        static_cast<std::size_t>(std::ceil(min_sup_ratio * db_size));

    // Build L1 + item support map (needed for Kulc of k-itemsets).
    std::unordered_map<Item, std::size_t> item_sup;
    for (const auto& txn : db) {
        for (Item it : txn) ++item_sup[it];
    }

    std::vector<Itemset> level;
    std::unordered_map<Itemset, std::size_t, ItemsetHash> level_set;

    for (const auto& [item, c] : item_sup) {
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

    // ----- Levels 2..k with Kulc post-filter.
    while (!level.empty()) {
        auto candidates = generate_candidates(level, level_set);
        if (candidates.empty()) break;

        result.total_candidates += candidates.size();

        std::unordered_map<Itemset, std::size_t, ItemsetHash> counts;
        counts.reserve(candidates.size() * 2);
        for (auto& c : candidates) counts.emplace(std::move(c), 0);

        for (const auto& txn : db) {
            for (auto& [c, cnt] : counts) {
                if (c.size() <= txn.size() && subset_sorted(c, txn)) ++cnt;
            }
        }

        std::vector<Itemset> next;
        std::unordered_map<Itemset, std::size_t, ItemsetHash> next_set;
        for (auto& [c, cnt] : counts) {
            if (cnt < min_sup) continue;

            // NIV filter: drop if any pairwise Kulc < threshold.
            if (c.size() >= 2) {
                double mk = min_pairwise_kulc(c, cnt, item_sup, db_size);
                if (mk < kulc_threshold) continue;
            }

            next.push_back(c);
            next_set.emplace(c, cnt);
            result.frequent.push_back({c, cnt});
        }
        std::sort(next.begin(), next.end());
        level = std::move(next);
        level_set = std::move(next_set);
        if (!level.empty()) result.max_level = level.front().size();
    }

    return result;
}

}  // namespace fim
