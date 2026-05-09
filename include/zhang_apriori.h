#pragma once

#include "apriori.h"
#include "dataset.h"

namespace fim {

// Improved Apriori — Zhang & Zhang (2023).
// Two optimizations over classical Apriori, taken directly from the paper:
//
//  1. Hash table for frequent itemset storage: candidate membership is
//     checked in O(1) using an unordered_map instead of linear search.
//
//  2. Hash-based candidate pruning (DHP): during the level-k database scan,
//     a hash table H_{k+1} is built by hashing all (k+1)-subsets of frequent
//     items found in each transaction. Before full support counting of C_{k+1},
//     any candidate whose hash-bucket count is below min_sup is pruned — this
//     is safe because the bucket count is an upper bound on support.
//     Hash pruning is applied for k+1 <= 4 (C(37,4)~66k subsets per txn max).
//
// Reference:
//   X. Zhang and J. Zhang, "Analysis and research on library user behavior
//   based on apriori algorithm," Measurement: Sensors, vol. 27, 2023,
//   Art. no. 100802. DOI: 10.1016/j.measen.2023.100802
AprioriResult zhang_apriori(const Database& db, double min_sup_ratio);

}  // namespace fim
