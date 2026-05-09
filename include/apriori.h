#pragma once

#include "dataset.h"
#include "metrics.h"

#include <cstdint>
#include <vector>

namespace fim {

using Itemset = std::vector<Item>;

struct FrequentItemset {
    Itemset items;
    std::size_t support;
};

struct AprioriResult {
    std::vector<FrequentItemset> frequent;
    std::size_t total_candidates = 0;
    std::size_t max_level = 0;
};

// Classical Apriori (Agrawal & Srikant, 1994).
// min_sup_ratio is the relative support threshold in [0,1].
AprioriResult apriori(const Database& db, double min_sup_ratio);

}  // namespace fim
