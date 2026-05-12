#pragma once

#include "apriori.h"
#include "dataset.h"

namespace fim {

// Sequential equivalent of the DATID (Distributed Apriori-TID) algorithm
// from: Fernandez-Basso et al., "New Spark solutions for distributed frequent
// itemset and association rule mining algorithms", Cluster Computing (2024).
//
// Key difference from classical Apriori (Algorithm 2 in the paper):
//   Phase 1 – find frequent 1-items, then build ArrayData by removing
//              infrequent items from every transaction.
//   Phase 2 – count candidate support over ArrayData, not the original DB.
//              This reduces the data scanned in every iteration.
AprioriResult datid(const Database& db, double min_sup_ratio);

}  // namespace fim
