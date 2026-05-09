#include "dataset.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>
#include <stdexcept>

namespace fim {

Database load_fimi(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("cannot open dataset: " + path);
    }
    Database db;
    db.reserve(1 << 14);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        Transaction txn;
        std::istringstream iss(line);
        Item item;
        while (iss >> item) {
            txn.push_back(item);
        }
        if (txn.empty()) continue;
        std::sort(txn.begin(), txn.end());
        txn.erase(std::unique(txn.begin(), txn.end()), txn.end());
        db.push_back(std::move(txn));
    }
    return db;
}

DatasetStats compute_stats(const Database& db) {
    DatasetStats s;
    s.num_transactions = db.size();
    if (db.empty()) return s;

    std::set<Item> distinct;
    s.min_item_id = std::numeric_limits<Item>::max();
    for (const auto& txn : db) {
        s.total_item_occurrences += txn.size();
        s.max_transaction_length = std::max(s.max_transaction_length, txn.size());
        for (Item it : txn) {
            distinct.insert(it);
            if (it < s.min_item_id) s.min_item_id = it;
            if (it > s.max_item_id) s.max_item_id = it;
        }
    }
    s.num_distinct_items = distinct.size();
    s.avg_transaction_length =
        static_cast<double>(s.total_item_occurrences) / static_cast<double>(s.num_transactions);
    return s;
}

}  // namespace fim
