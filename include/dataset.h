#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fim {

using Item = uint32_t;
using Transaction = std::vector<Item>;
using Database = std::vector<Transaction>;

struct DatasetStats {
    std::size_t num_transactions = 0;
    std::size_t num_distinct_items = 0;
    std::size_t total_item_occurrences = 0;
    double avg_transaction_length = 0.0;
    std::size_t max_transaction_length = 0;
    Item min_item_id = 0;
    Item max_item_id = 0;
};

Database load_fimi(const std::string& path);

DatasetStats compute_stats(const Database& db);

}  // namespace fim
