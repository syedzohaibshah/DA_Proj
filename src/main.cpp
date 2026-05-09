#include "apriori.h"
#include "dataset.h"
#include "metrics.h"
#include "zhang_apriori.h"
#include "apriori_vertical.h"
#include "apriori_parallel.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void usage(const char* prog) {
    std::cerr << "usage: " << prog << " <algorithm> <dataset.dat> <min_sup_ratio> [extra]\n"
              << "  algorithm: apriori | zhang | vertical | parallel\n"
              << "  min_sup_ratio: float in (0, 1], e.g. 0.30\n"
              << "  extra (parallel only): num_threads (default = hw concurrency)\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) { usage(argv[0]); return 1; }

    const std::string algo = argv[1];
    const std::string path = argv[2];
    const double      sup  = std::stod(argv[3]);

    fim::Database db;
    try {
        db = fim::load_fimi(path);
    } catch (const std::exception& e) {
        std::cerr << "load error: " << e.what() << "\n";
        return 1;
    }
    auto stats = fim::compute_stats(db);
    std::cerr << "loaded " << path << ": " << stats.num_transactions << " txns, "
              << stats.num_distinct_items << " items, avg|t|="
              << stats.avg_transaction_length << "\n";

    fim::Timer t;
    std::size_t freq = 0, cand = 0, lvl = 0;

    if (algo == "apriori") {
        auto r = fim::apriori(db, sup);
        freq = r.frequent.size(); cand = r.total_candidates; lvl = r.max_level;
    } else if (algo == "zhang") {
        auto r = fim::zhang_apriori(db, sup);
        freq = r.frequent.size(); cand = r.total_candidates; lvl = r.max_level;
    } else if (algo == "vertical") {
        auto r = fim::apriori_vertical(db, sup);
        freq = r.frequent.size(); cand = r.total_candidates; lvl = r.max_level;
    } else if (algo == "parallel") {
        unsigned threads = (argc >= 5) ? static_cast<unsigned>(std::stoi(argv[4])) : 0;
        auto r = fim::apriori_parallel(db, sup, threads);
        freq = r.frequent.size(); cand = r.total_candidates; lvl = r.max_level;
    } else {
        usage(argv[0]); return 1;
    }

    const double ms  = t.elapsed_ms();
    const double mem = fim::peak_memory_mb();

    std::cout << "algo,dataset,min_sup,elapsed_ms,peak_mem_mb,freq_itemsets,candidates,max_level\n"
              << algo << "," << path << "," << sup << "," << ms << "," << mem << ","
              << freq << "," << cand << "," << lvl << "\n";
    return 0;
}
