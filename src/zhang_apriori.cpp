#include "zhang_apriori.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fim {

namespace {

// ── Hash utilities ────────────────────────────────────────────────────────────

static constexpr std::size_t HTABLE_SIZE = 1u << 13;  // 8192 buckets

inline std::size_t hash_itemset(const Itemset& s) noexcept {
    std::size_t h = 2166136261ULL;
    for (Item x : s) { h ^= static_cast<std::size_t>(x); h *= 16777619ULL; }
    return h & (HTABLE_SIZE - 1u);
}

struct ItemsetHash {
    std::size_t operator()(const Itemset& v) const noexcept {
        std::size_t h = 1469598103934665603ULL;
        for (Item x : v) { h ^= static_cast<std::size_t>(x); h *= 1099511628211ULL; }
        return h;
    }
};

// ── Subset enumeration ────────────────────────────────────────────────────────

// Call `fn` for every `size`-subset of `items` (items must be sorted).
// Skips enumeration when C(items.size(), size) would exceed MAX_SUBSETS.
static constexpr std::size_t MAX_SUBSETS = 50000;

static void enumerate_subsets(const Itemset& items,
                               std::size_t size,
                               std::size_t max_count,
                               const std::function<void(const Itemset&)>& fn) {
    if (items.size() < size) return;
    Itemset sub(size);
    std::size_t count = 0;

    std::function<void(std::size_t, std::size_t)> rec =
        [&](std::size_t start, std::size_t depth) {
            if (count >= max_count) return;
            if (depth == size) { fn(sub); ++count; return; }
            for (std::size_t i = start; i + (size - depth) <= items.size(); ++i) {
                sub[depth] = items[i];
                rec(i + 1, depth + 1);
                if (count >= max_count) return;
            }
        };
    rec(0, 0);
}

// ── Candidate generation (same join as classical Apriori) ────────────────────

static std::vector<Itemset>
generate_candidates(const std::vector<Itemset>& prev,
                    const std::unordered_map<Itemset, std::size_t, ItemsetHash>& prev_set) {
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

            // Apriori subset pruning.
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
        if (cand[i] == txn[j]) { ++i; ++j; }
        else if (cand[i] < txn[j]) return false;
        else ++j;
    }
    return i == cand.size();
}

}  // namespace

// ── Public implementation ────────────────────────────────────────────────────

AprioriResult zhang_apriori(const Database& db, double min_sup_ratio) {
    AprioriResult result;
    if (db.empty() || min_sup_ratio <= 0.0) return result;

    const std::size_t min_sup =
        static_cast<std::size_t>(std::ceil(min_sup_ratio * db.size()));

    // ── Level 1: count individual items + build size-2 hash table (DHP). ────────
    std::unordered_map<Item, std::size_t> item_counts;
    item_counts.reserve(512);
    std::vector<std::size_t> h2(HTABLE_SIZE, 0);
    for (const auto& txn : db) {
        for (Item it : txn) ++item_counts[it];
        // Hash all pairs in this transaction → size-2 hash table for C2 pruning.
        for (std::size_t i = 0; i < txn.size(); ++i)
            for (std::size_t j = i + 1; j < txn.size(); ++j) {
                Itemset pair = {txn[i], txn[j]};
                h2[hash_itemset(pair)]++;
            }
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

    // Set of all frequent items for fast membership test during hash building.
    std::unordered_set<Item> freq_items;
    for (const auto& [item, c] : item_counts)
        if (c >= min_sup) freq_items.insert(item);

    // Hash table for next level — initialised with the size-2 table we just built.
    std::vector<std::size_t> next_htable = h2;
    bool htable_valid = true;   // h2 is ready to filter C2

    // ── Levels 2..k ───────────────────────────────────────────────────────────
    while (!level.empty()) {
        auto candidates = generate_candidates(level, level_set);
        if (candidates.empty()) break;

        const std::size_t next_size = level.front().size() + 2; // (k+1)+1

        // Optimization 2 — DHP hash filter.
        // Prune candidates whose hash-bucket count < min_sup.
        // The bucket count is an upper bound on support, so pruning is safe.
        std::size_t pruned_by_hash = 0;
        if (htable_valid) {
            std::vector<Itemset> filtered;
            filtered.reserve(candidates.size());
            for (auto& c : candidates) {
                if (next_htable[hash_itemset(c)] >= min_sup) {
                    filtered.push_back(std::move(c));
                } else {
                    ++pruned_by_hash;
                }
            }
            candidates = std::move(filtered);
        }
        result.total_candidates += candidates.size() + pruned_by_hash;

        if (candidates.empty()) break;

        // ── Count support (Optimization 1: hash map O(1) storage) ────────────
        std::unordered_map<Itemset, std::size_t, ItemsetHash> counts;
        counts.reserve(candidates.size() * 2);
        for (const auto& c : candidates) counts.emplace(c, 0);

        // Reset hash table for the level after next (H_{k+2}).
        std::fill(next_htable.begin(), next_htable.end(), 0);
        htable_valid = (next_size <= 4);  // only build for small sizes

        for (const auto& txn : db) {
            // Count candidates.
            for (auto& [c, cnt] : counts)
                if (c.size() <= txn.size() && subset_sorted(c, txn)) ++cnt;

            // Build hash table for next level (DHP).
            if (htable_valid) {
                Itemset freq_in_txn;
                freq_in_txn.reserve(txn.size());
                for (Item it : txn)
                    if (freq_items.count(it)) freq_in_txn.push_back(it);

                enumerate_subsets(freq_in_txn, next_size, MAX_SUBSETS,
                                  [&](const Itemset& sub) {
                                      next_htable[hash_itemset(sub)]++;
                                  });
            }
        }

        // ── Promote frequent candidates to next level ─────────────────────────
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

        // Update freq_items to only include items that appear in level+1.
        freq_items.clear();
        for (const auto& is : next)
            for (Item it : is) freq_items.insert(it);

        level = std::move(next);
        level_set = std::move(next_set);
        if (!level.empty()) result.max_level = level.front().size();
    }

    return result;
}

}  // namespace fim
