#pragma once

#include "apriori.h"
#include "dataset.h"

namespace fim {

// NIV-Apriori (2023): classical Apriori augmented with a null-invariant
// correlation filter. After level-k frequent itemsets are produced by support
// pruning, an additional Kulczynski-measure check removes itemsets whose
// pairwise null-invariant correlation falls below `kulc_threshold`. The
// surviving itemsets seed the next level, which contracts the candidate space.
//
// Reference:
//   H. A. Duy, B. T. Vinh, P. D. Hung, "An Improved Apriori Algorithm for
//   Interestingness of Association Rules: A Case Study on the Mushroom Dataset",
//   ICICT 2023, Springer, pp. 255-267. DOI: 10.1007/978-981-99-3091-3_20
AprioriResult niv_apriori(const Database& db,
                          double min_sup_ratio,
                          double kulc_threshold = 0.5);

}  // namespace fim
