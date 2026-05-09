#pragma once

#include "apriori.h"
#include "dataset.h"

namespace fim {

// Optimization #1: vertical tid-list representation.
// Each item is mapped to its TID set; support of an itemset is the size of
// the intersection of its members' TID sets. Eliminates repeated full scans
// of the horizontal database.
AprioriResult apriori_vertical(const Database& db, double min_sup_ratio);

}  // namespace fim
