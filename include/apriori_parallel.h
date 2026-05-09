#pragma once

#include "apriori.h"
#include "dataset.h"

namespace fim {

// Optimization #2: parallel support counting.
// At each level, partitions the candidate set across worker threads, each
// counting its slice over the (read-only) database, then merges. Pass 0 for
// `num_threads` to use std::thread::hardware_concurrency().
AprioriResult apriori_parallel(const Database& db,
                               double min_sup_ratio,
                               unsigned num_threads);

}  // namespace fim
