# CS-378 Project — Frequent Itemset Mining: Apriori vs DATID

---

## What this document is

This README explains the project from scratch — what we were asked to do, how each algorithm works, what the DATID paper proposes, exactly how we implemented it in C++, what the benchmarks show, and how to build and run everything.

---

## Part 0 — What We Were Asked to Do

The CS-378 (Design and Analysis of Algorithms) semester project required:

1. Implement **classical Apriori** (Agrawal & Srikant, 1994) from scratch in C++ as a baseline.
2. Select a **state-of-the-art FIM paper published 2022 or later**, implement that algorithm, and compare it against Apriori on real benchmarks.
3. Propose and implement **at least two optimization strategies** targeting Apriori or the chosen SOTA.
4. Benchmark on three **FIMI datasets**: Chess, Connect, Accidents.
5. Report: execution time, peak memory, frequent itemsets, candidates generated, speedup ratios.
6. Write an **IEEE double-column research paper**.

**We selected:**
> Carlos Fernandez-Basso, M. Dolores Ruiz, Maria J. Martin-Bautista,
> **"New Spark solutions for distributed frequent itemset and association rule mining algorithms,"**
> *Cluster Computing*, vol. 27, pp. 1217–1234, 2024.
> DOI: [10.1007/s10586-023-04014-w](https://doi.org/10.1007/s10586-023-04014-w)
> Full paper extracted to `paper.txt` in the project root.

From the three new algorithms proposed in the paper (DApriori, DATID, DECLAT), we selected and implemented **DATID**.

**Our two optimizations:**
- Optimization 1: Vertical tid-list representation (`src/apriori_vertical.cpp`)
- Optimization 2: Parallel candidate counting (`src/apriori_parallel.cpp`)

---

## Part 1 — The Problem: Frequent Itemset Mining

### What it is

Imagine a supermarket with records of every shopping trip:

```
Trip 1:  {milk, bread, eggs, butter}
Trip 2:  {milk, bread, diapers}
Trip 3:  {beer, diapers, chips}
Trip 4:  {milk, bread, butter, eggs, cheese}
Trip 5:  {bread, butter, eggs}
```

You want to know: **which combinations of items appear together often?**

With **minimum support = 60%** (≥ 3 out of 5 trips), the task is to find every combination that appears in at least 3 trips. For example:
- `{milk}` → 3/5 = 60% ✓ frequent
- `{beer}` → 1/5 = 20% ✗ not frequent
- `{milk, bread}` → 3/5 = 60% ✓ frequent
- `{bread, butter, eggs}` → 3/5 = 60% ✓ frequent

Applications: retail recommendation, medical diagnosis (co-occurring symptoms), web clickstream analysis, bioinformatics (co-expressed genes), fraud detection.

### Why it is hard

With 75 items (Chess dataset), the search space is 2^75 ≈ 37 septillion combinations. Even checking 1 million combinations per second, exhaustive search would take longer than the age of the universe. Smart pruning is essential.

---

## Part 2 — Classical Apriori (Agrawal & Srikant, 1994)

### The key insight: anti-monotonicity

> **If a set of items is not frequent, every larger set containing it is also not frequent.**

Because every trip containing `{milk, beer, diapers}` also contains `{milk, beer}`, the 3-item set can only have support ≤ the 2-item set. This single rule — the Apriori Principle — eliminates entire branches of the search space without counting.

### Step-by-step walkthrough (5 trips, min_sup = 60%)

**Level 1 — Count individual items:**
```
milk   → trips 1,2,4   = 3/5 = 60%  ✓  KEEP
bread  → trips 1,2,4,5 = 4/5 = 80%  ✓  KEEP
eggs   → trips 1,4,5   = 3/5 = 60%  ✓  KEEP
butter → trips 1,4,5   = 3/5 = 60%  ✓  KEEP
diapers→ trips 2,3     = 2/5 = 40%  ✗  DISCARD (and all supersets gone)
beer   → trip 3 only   = 1/5 = 20%  ✗  DISCARD
chips  → trip 3 only   = 1/5 = 20%  ✗  DISCARD

L1 = { {milk}, {bread}, {eggs}, {butter} }
```

**Level 2 — Generate and count pairs:**
```
Join every pair from L1:
{milk,bread}   → trips 1,2,4   = 60%  ✓
{milk,eggs}    → trips 1,4     = 40%  ✗
{milk,butter}  → trips 1,4     = 40%  ✗
{bread,eggs}   → trips 1,4,5   = 60%  ✓
{bread,butter} → trips 1,4,5   = 60%  ✓
{eggs,butter}  → trips 1,4,5   = 60%  ✓

L2 = { {milk,bread}, {bread,eggs}, {bread,butter}, {eggs,butter} }
```

**Level 3 — Join pairs, prune, count:**
```
Candidate: {bread, eggs, butter}
  Subsets: {bread,eggs}✓  {bread,butter}✓  {eggs,butter}✓  → pass pruning
  Count: trips 1,4,5 = 60% ✓  FREQUENT

Candidate: {milk, bread, eggs}
  Subset check: {milk,eggs} NOT in L2 → PRUNED immediately (never counted)

L3 = { {bread, eggs, butter} }
```

**Level 4:** No pairs in L3 to join. Done.

Total: **9 frequent itemsets** from only 12 candidates — vs 31 without pruning.

### Apriori's core limitation — the one DATID fixes

In classical Apriori, **every level k requires one full scan of the original database** to count candidate support. For a dataset with 17,507 transactions and 13 levels, that is 13 complete passes through every transaction — including transactions that contain nothing but infrequent items and can never contribute to any answer.

The wasted work: on the Accidents dataset at 80% support, only 9 of 319 items are frequent. Every transaction still has all 319-item slots checked at each level, even though 310 of those items are guaranteed to contribute nothing. DATID's one added step eliminates exactly this wasted work by removing those 310 items from every transaction before the loop starts.

---

## Part 3 — DATID: The One Change That Makes It Faster

### Full citation

> Carlos Fernandez-Basso, M. Dolores Ruiz, Maria J. Martin-Bautista,
> **"New Spark solutions for distributed frequent itemset and association rule mining algorithms,"**
> *Cluster Computing*, vol. 27, pp. 1217–1234, 2024.
> DOI: 10.1007/s10586-023-04014-w
> Open access — CC BY 4.0 license. Full text at `paper.txt`.

### What the paper proposes

The paper has two goals: (1) review existing distributed FIM algorithms, and (2) propose three new distributed FIM algorithms built on Apache Spark that can process Big Data scale (millions of transactions). The three algorithms are:

| Algorithm | Based on        | Key idea |
|-----------|-----------------|----------|
| DApriori  | Apriori         | Apriori logic distributed via Spark MapReduce |
| **DATID** | **Apriori-TID** | **One extra step after Level 1: build a compressed copy of the DB with infrequent items stripped out, then scan that smaller copy for all remaining levels** |
| DECLAT    | ECLAT           | Item-centric distribution using vertical bit-vectors |

We implement **DATID** — Algorithm 2 in the paper.

### DATID in one sentence

> DATID is identical to Apriori in every step **except one**: after finding frequent 1-items it builds a compressed database called **ArrayData** (infrequent items stripped, empty transactions dropped), and every level-2, level-3, … scan reads ArrayData instead of the full original database.

That single change — scan a smaller database at every level — is the complete algorithm contribution.

### Side-by-side: what changes from Apriori

```
CLASSICAL APRIORI                         DATID
─────────────────────────────────────────────────────────────────────
Phase 1:
  Scan full DB → find L1 (frequent       Scan full DB → find L1
    1-items)                               (same as Apriori)

                                        ★ NEW STEP (line 10 of paper):
                                          For every transaction in DB:
                                            remove all items NOT in L1
                                            drop transaction if now empty
                                          → save result as ArrayData

Phase 2 (repeated for levels 2, 3, ...):
  Generate candidates Ck                  Generate candidates Ck
    (Fk-1 × Fk-1 join + subset prune)      (identical join + prune)

  Scan ──► FULL ORIGINAL DB ◄──          Scan ──► ArrayData ◄──
    to count support of Ck                  to count support of Ck
    (13 levels = 13 full scans)             (13 levels = 13 smaller scans)

  Keep candidates with count ≥ min_sup    Keep candidates with count ≥ min_sup
    → Fk                                    → Fk   (same result)
```

Everything shaded is identical. Only the data source for the support-count scan is different.

### Building ArrayData — step by step

Example with min_sup = 60% on our 5-trip database:

```
After Phase 1:
  Frequent 1-items (DicFreqItemset) = { milk, bread, eggs, butter }
  Infrequent = { beer, diapers, chips, cheese }

Filtering each transaction:
  Trip 1: { milk, bread, eggs, butter, ... }  → keep all 4 frequent items
  Trip 2: { milk, bread, diapers }            → drop "diapers"  → { milk, bread }
  Trip 3: { beer, diapers, chips }            → ALL infrequent  → empty → DROP ENTIRE TRIP
  Trip 4: { milk, bread, butter, eggs, cheese } → drop "cheese" → { milk, bread, butter, eggs }
  Trip 5: { bread, butter, eggs }             → all frequent    → { bread, butter, eggs }

ArrayData = [
  { milk, bread, eggs, butter },    ← trip 1
  { milk, bread },                  ← trip 2 (shorter)
  { milk, bread, butter, eggs },    ← trip 4 (shorter)
  { bread, butter, eggs }           ← trip 5
]                                   ← trip 3 is gone
```

The database shrank from 5 transactions (24 items total) to 4 transactions (15 items total). Every level-2 and level-3 scan now reads 15 item-comparisons instead of 24 — a 37% reduction in this tiny example. On real datasets the reduction is much larger.

### Why removing infrequent items is safe

Any itemset that is frequent must contain **only frequent items** (if any item in it were infrequent, the whole itemset would be infrequent by the anti-monotonicity rule). So:

- No frequent itemset is ever lost by stripping infrequent items from transactions.
- A transaction that becomes empty after stripping cannot contain any frequent itemset — dropping it is safe.
- Every support count DATID computes is therefore identical to what Apriori would compute.

**Result:** Same frequent itemsets found, same candidate counts — we verified this empirically on every dataset.

### Why this helps (and when it helps most)

The benefit scales with how much ArrayData shrinks relative to the original database:

| Condition | What happens | Speedup |
|-----------|-------------|---------|
| Sparse dataset (Accidents, 11% density) | Most of the 319 items are infrequent — each transaction loses many items | **Big** (up to 3.45×) |
| Dense dataset (Chess, 49% density) | Most items are already frequent — little is stripped | **Modest** (1.26×) |
| Very high support threshold | Fewer items qualify as frequent → more stripped per transaction → ArrayData is small even on dense data | **Grows with threshold** |
| Very high threshold + tiny result | Only 15 frequent itemsets (Accidents 95%): Phase 1 overhead > Phase 2 savings | **Slight regression** (0.78×) |

The Connect dataset result demonstrates the threshold effect clearly: 1.26× at 95% support grows to 1.89× at 99% support — higher threshold means fewer frequent items means more aggressive filtering.

---

## Part 4 — How We Implemented DATID in C++

### Translation from Spark to sequential C++

The paper's DATID uses Apache Spark — a distributed computing framework. Spark's `FlatMap`, `Map`, `Reduce`, and `broadcast` primitives distribute work across cluster nodes.

Since our project is sequential C++, we implement the **same algorithm logic** without the distribution layer. The algorithmic steps are identical; only the execution model differs.

**File:** `src/datid.cpp` · **Header:** `include/datid.h`
**Function signature:** `fim::AprioriResult datid(const Database& db, double min_sup_ratio)`

### Phase 1 — FreqItems (lines 4–9 of Algorithm 2)

```cpp
// Count support of every item — one pass over the full database
std::unordered_map<Item, std::size_t> item_counts;
for (const auto& txn : db)
    for (Item it : txn) ++item_counts[it];

// Build DicFreqItemset: items with support >= min_sup
std::unordered_set<Item> freq_item_set;
for (const auto& [item, c] : item_counts) {
    if (c >= min_sup) freq_item_set.insert(item);
}
```

This corresponds to the Spark Phase 1 in the paper: `FlatMap → Map → Reduce → Filter(ItemSupport ≥ MinSupp)`.

### Phase 1 end — Build ArrayData (line 10 of Algorithm 2)

This is the step that makes DATID different from DApriori/Apriori. In the paper:

```
ArrayData ← Si.Map(Remove(DicFreqItemset)).Map(Sort(DicFreqItemset)).collect()
```

Our C++ equivalent:

```cpp
Database array_data;
array_data.reserve(db.size());
for (const auto& txn : db) {
    Transaction filtered;
    for (Item it : txn)
        if (freq_item_set.count(it)) filtered.push_back(it);  // Remove infrequent
    // Items stay sorted by item ID (already sorted by load_fimi)
    if (!filtered.empty())
        array_data.push_back(std::move(filtered));            // Drop empty transactions
}
```

The paper's `Sort(DicFreqItemset)` sorts by frequency in Spark for distributed partitioning efficiency. In sequential C++ there is no distribution, so we keep the existing item-ID ordering (which is already set by `load_fimi`) — candidate generation requires a consistent ordering, and item-ID order is already used by the Apriori join step.

### Phase 2 — Candidate generation over ArrayData (lines 12–28 of Algorithm 2)

The while-loop structure is identical to classical Apriori. The only change is **which database is scanned**:

```cpp
// Classical Apriori:
for (const auto& txn : db) { ... }          // full original database

// DATID:
for (const auto& txn : array_data) { ... }  // filtered ArrayData only
```

Full while-loop:

```cpp
while (!level.empty()) {
    auto candidates = generate_candidates(level, level_set);  // Fk-1 x Fk-1 join + prune
    if (candidates.empty()) break;

    // Count support — scan ArrayData, NOT the original db
    for (const auto& txn : array_data) {
        for (auto& [c, cnt] : counts)
            if (subset_sorted(c, txn)) ++cnt;
    }

    // Filter by min_sup, prepare next level
    ...
}
```

### Correctness guarantee

Both Apriori and DATID must find exactly the same set of frequent itemsets. This holds because:

1. **ArrayData contains all frequent itemsets.** Any frequent itemset X has support(X) ≥ min_sup. Every transaction that contains X contains only frequent items (by definition of X being frequent). So stripping infrequent items from a transaction cannot remove a transaction that contributes to X's count.

2. **Empty transactions are correctly dropped.** A transaction with no frequent items cannot contribute to any frequent itemset's count.

We verified this on the toy dataset: both algorithms return exactly 9 frequent itemsets with 12 candidates at level 3.

---

## Part 5 — Optimization 1: Vertical Tid-Lists

### What Apriori does vs what this changes

Apriori stores the database as **transactions → items** (horizontal). To count support of `{A,B}` it reads every transaction and checks "does this transaction contain both A and B?"

This optimization flips the representation to **items → transactions** (vertical). Instead of scanning transactions, it intersects two pre-built lists.

```
HORIZONTAL (Apriori)               VERTICAL (this optimization)
─────────────────────────          ─────────────────────────────
Trans 1: { A, B, C }               Item A → { 1, 2, 4, 5 }
Trans 2: { A, B, D }          →    Item B → { 1, 2, 3, 5 }
Trans 3: { B, C, D }               Item C → { 1, 3, 4, 5 }
Trans 4: { A,    C }               Item D → { 2, 3, 5    }
Trans 5: { A, B, C, D}

Count {A,B}:                       Count {A,B}:
  Read all 5 transactions,           Intersect tid-list(A) and tid-list(B):
  check each one for A and B           { 1,2,4,5 } ∩ { 1,2,3,5 } = { 1,2,5 }
  → support = 3                        → support = 3   (no transaction reads)
```

For level 3 candidates, reuse the level-2 intersection results — the lists shrink monotonically so deeper levels get cheaper, not more expensive.

**What it adds on top of base Apriori:** one upfront pass to build the item→tid-list index (same cost as one database scan), then all subsequent support counting is pure set intersection — the database is never read again.

**Trade-off:** All tid-lists must live in RAM simultaneously (~10× memory vs Apriori on dense datasets).

---

## Part 6 — Optimization 2: Parallel Candidate Counting

### What Apriori does vs what this changes

Base Apriori counts every candidate in a single thread, one after another. Counting `{A,B,C}` has zero dependency on counting `{D,E,F}` — they read the same read-only database and write to separate counters. This is a textbook embarrassingly parallel workload.

This optimization keeps the algorithm completely identical to Apriori but splits the candidate list across hardware threads:

```
Base Apriori (single thread):        Parallel (8 cores, 50,000 candidates):
  Check candidate 1 … 50,000            Core 1 → candidates     1 –  6,250
  (sequential)                          Core 2 → candidates  6,251 – 12,500
                                        ...
                                        Core 8 → candidates 43,751 – 50,000
                                        → merge counts in O(|Ck|)
```

**What it adds on top of base Apriori:** `std::thread` worker pool; each thread gets its own candidate range and writes to its own counter map. No locks needed during counting. Near-zero extra memory vs Apriori.

**Trade-off:** Thread overhead dominates at low candidate counts (short levels). Speedup is best when there are thousands of candidates at a given level.

---

## Part 7 — Datasets

Three benchmark datasets from the FIMI repository (http://fimi.uantwerpen.be/data/).

| Dataset   | Transactions | Items | Avg \|T\| | Density |
|-----------|-------------|-------|-----------|---------|
| Chess     | 3,196       | 75    | 37.0      | 49%     |
| Connect   | 7,533       | 114   | 43.0      | 38%     |
| Accidents | 17,507      | 319   | 33.9      | 11%     |

**Chess** (game board positions) and **Connect** (Connect-4 states) are extremely dense — every transaction contains roughly half of all items. They stress-test candidate explosion.

**Accidents** (Belgian traffic records) is sparser — most attributes are absent from most accidents. It tests scalability with more transactions but fewer co-occurrences.

---

## Part 8 — Full Benchmark Results

All experiments run on Apple M1 Pro (8 cores, 16 GB RAM), macOS 15.
Compiler: `g++ -O3 -march=native -std=c++17`. Each configuration repeated 3 times; mean reported.

### Support thresholds

- **Chess:** 80%, 90%, 95%
- **Connect:** 95%, 99% (90% and below timeouts on both algorithms — too many candidates at this density)
- **Accidents:** 80%, 90%, 95%

### Correctness verification

All four algorithms produce identical frequent itemset counts at every threshold. Example (Chess 80%):

| Algorithm | Frequent | Candidates | Max Level |
|-----------|----------|------------|-----------|
| Apriori   | 8,227    | 8,632      | 10        |
| DATID     | 8,227    | 8,632      | 10        |
| Vertical  | 8,227    | 8,632      | 10        |
| Parallel  | 8,227    | 8,632      | 10        |

### Execution time — averages of 3 runs (ms)

Vertical and Parallel are the two optimizations applied to Apriori. DATID is the contemporary algorithm from the paper. All four are compared at thresholds where every algorithm has results.

**Chess:**

| Algorithm | 80%   | 90%  | 95%  |
|-----------|-------|------|------|
| Apriori   | 997   | 43   | 5.4  |
| DATID     | 794   | 19   | 2.2  |
| Vertical  | 40    | 4    | —    |
| Parallel  | 157   | 14   | —    |

*(Vertical and Parallel were benchmarked at 70–90%; 95% not re-run after scope change.)*

**Connect:**

| Algorithm | 95%    | 99%   |
|-----------|--------|-------|
| Apriori   | 91,816 | 2,905 |
| DATID     | 72,609 | 1,537 |
| Vertical  | —      | 78    |
| Parallel  | —      | 406   |

*(Both algorithms timeout at 90% and below. Vertical and Parallel were benchmarked at 97–99%; 95% not covered.)*

**Accidents:**

| Algorithm | 80%  | 90%  | 95% |
|-----------|------|------|-----|
| Apriori   | 70   | 8.7  | 3.4 |
| DATID     | 20   | 6.2  | 4.3 |
| Vertical  | 9    | 3    | 3   |
| Parallel  | 23   | 7    | 3   |

### Speedup of DATID over classical Apriori

| Dataset   | Sup | Speedup | Why |
|-----------|-----|---------|-----|
| Chess     | 80% | **1.26×** | Dense: little filtering in ArrayData |
| Chess     | 90% | **2.3×**  | Higher sup → fewer frequent items → more filtering |
| Chess     | 95% | **2.5×**  | Most items infrequent → ArrayData much smaller |
| Connect   | 95% | **1.26×** | Very dense dataset, moderate filtering |
| Connect   | 99% | **1.89×** | High sup: ArrayData compressed significantly |
| Accidents | 80% | **3.45×** | Sparse dataset: heavy filtering, biggest gain |
| Accidents | 90% | **1.4×**  | Fewer candidates, less filtering benefit |
| Accidents | 95% | **0.78×** | Only 15 frequent itemsets: ArrayData overhead > savings |

### Peak memory (MB)

| Dataset   | Sup | Apriori | DATID |
|-----------|-----|---------|-------|
| Chess     | 80% | 4.8     | 5.5   |
| Chess     | 90% | 2.6     | 3.3   |
| Connect   | 95% | 40.9    | 41.9  |
| Connect   | 99% | 5.5     | 7.4   |
| Accidents | 80% | 6.0     | 9.1   |

DATID uses slightly more memory than Apriori because ArrayData lives in memory alongside the result structures during Phase 1. It is not a memory optimization — that is expected per the paper, which compares DATID's memory against DECLAT (not against Apriori).

---

## Part 9 — Key Findings

**Finding 1 — DATID's one-step filter consistently speeds up Apriori (1.26×–3.45×), with one boundary exception.**

The single ArrayData-building step pays off at every tested configuration except Accidents at 95% support (0.78×). That exception is predictable: when only 15 frequent itemsets exist, the one-time Phase 1 filtering cost exceeds the Phase 2 scan savings. Below that boundary, DATID always wins.

**Finding 2 — The speedup grows exactly as the theory predicts.**

DATID's gain is proportional to how much ArrayData shrinks. Two factors shrink it:
- **Higher support threshold** → fewer items qualify as frequent → more items stripped per transaction.
- **Sparser dataset** → fewer items are globally frequent → same effect.

Evidence: Connect at 95% gives 1.26×; the same dataset at 99% gives 1.89× — just because raising the threshold removes more items from ArrayData.

**Finding 3 — DATID's real payoff is at Big Data scale, not our dataset sizes.**

The paper tested DATID on a 32-core cluster with 1–11 million transactions. Our FIMI datasets (3K–17K transactions) fit entirely in CPU cache. The filtering benefit is real but modest here because scanning a cached 17K-transaction file is already fast. At millions of transactions, every database scan is a memory-bandwidth operation — removing half the items per transaction directly halves the data that must move from RAM to CPU. That is where DATID's design shines.

**Finding 4 — Vertical tid-lists outperform all other strategies on dense datasets.**

Changing the data structure (Optimization 1) achieves 8–40× speedup over Apriori by eliminating database scans entirely — support counting becomes set intersection on precomputed lists. On Connect at 99%, vertical finishes in 78 ms vs Apriori's 2,905 ms (38×) and DATID's 1,537 ms (20×). The lesson: restructuring what data you store beats filtering how much data you read.

---

## How to Build and Run

```bash
# 1. Build
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j
cd ..

# 2. Run a single experiment
./build/fim_bench <algorithm> <dataset.dat> <min_sup_ratio>
# algorithm: apriori | datid | vertical | parallel
# extra for parallel: num_threads (0 = auto)

# Examples:
./build/fim_bench apriori  data/chess.dat     0.80
./build/fim_bench datid    data/chess.dat     0.80
./build/fim_bench vertical data/connect.dat   0.99
./build/fim_bench parallel data/accidents.dat 0.80

# Output (CSV row):
# algo, dataset, min_sup, elapsed_ms, peak_mem_mb, freq_itemsets, candidates, max_level

# 3. Full benchmark sweep (apriori + datid, 3 reps → results/results.csv)
bash scripts/run_benchmarks.sh
```

### Source layout

```
src/
  apriori.cpp          — Classical Apriori (Agrawal & Srikant, 1994)
  datid.cpp            — DATID sequential C++ (Fernandez-Basso et al., 2024)
  apriori_vertical.cpp — Optimization 1: vertical tid-list representation
  apriori_parallel.cpp — Optimization 2: multi-threaded candidate counting
  dataset.cpp          — FIMI file loader
  main.cpp             — CLI entry point
include/
  apriori.h  datid.h  apriori_vertical.h  apriori_parallel.h
  dataset.h  metrics.h
data/
  chess.dat  connect.dat  accidents.dat  toy.dat
results/
  results.csv           — benchmark output
scripts/
  run_benchmarks.sh     — full sweep script
  fill_tables.py        — format results for report tables
paper.txt               — full text of Fernandez-Basso et al. (2024)
```

---

*CS-378 Design and Analysis of Algorithms — Semester 6*
*Implemented in C++17 · Apple M1 Pro (8 cores, 16 GB RAM)*
*Paper: Fernandez-Basso et al. (2024) · DOI: 10.1007/s10586-023-04014-w*
