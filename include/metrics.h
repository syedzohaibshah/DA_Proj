#pragma once

#include <chrono>
#include <cstddef>
#include <string>

#if defined(__APPLE__) || defined(__linux__)
#include <sys/resource.h>
#endif

namespace fim {

class Timer {
public:
    Timer() : start_(clock::now()) {}
    void reset() { start_ = clock::now(); }
    double elapsed_ms() const {
        return std::chrono::duration<double, std::milli>(clock::now() - start_).count();
    }

private:
    using clock = std::chrono::steady_clock;
    clock::time_point start_;
};

inline std::size_t peak_memory_bytes() {
#if defined(__APPLE__) || defined(__linux__)
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) return 0;
#if defined(__APPLE__)
    return static_cast<std::size_t>(ru.ru_maxrss);
#else
    return static_cast<std::size_t>(ru.ru_maxrss) * 1024UL;
#endif
#else
    return 0;
#endif
}

inline double peak_memory_mb() {
    return static_cast<double>(peak_memory_bytes()) / (1024.0 * 1024.0);
}

struct RunMetrics {
    std::string algorithm;
    std::string dataset;
    double min_sup_ratio = 0.0;
    std::size_t min_sup_count = 0;
    double elapsed_ms = 0.0;
    double peak_mem_mb = 0.0;
    std::size_t num_frequent_itemsets = 0;
    std::size_t num_candidates = 0;
    std::size_t max_level = 0;
};

}  // namespace fim
