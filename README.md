# CS-378 Project — Frequent Itemset Mining: Problem, Algorithms, and Findings

---

## What this document is

This README explains the project from scratch — what we were asked to do, what the problem is, how each algorithm works with concrete examples, what datasets we used, what the Zhang & Zhang (2023) paper proposes, what optimizations we built, and what the results mean. Build and run instructions are at the very end.

---

## Part 0 — What We Were Asked to Do

The CS-378 (Design and Analysis of Algorithms) semester project required:

1. Implement **classical Apriori** (Agrawal & Srikant, 1994) from scratch in C++ as a baseline.
2. Select a **state-of-the-art FIM paper published 2022 or later**, implement that algorithm, and compare it against Apriori on real benchmarks.
3. Propose and implement **at least two optimization strategies** targeting Apriori or the chosen SOTA.
4. Benchmark on three **FIMI datasets**: Chess, Connect, Accidents.
5. Report: execution time, peak memory, frequent itemsets, candidates generated, speedup ratios.
6. Write an **IEEE double-column research paper**.

**We selected:** Zhang, X. and Zhang, J., *"Analysis and research on library user behavior based on apriori algorithm,"* Measurement: Sensors, vol. 27, 2023. DOI: 10.1016/j.measen.2023.100802

**Our two optimizations:**
- Optimization 1: Vertical tid-list representation (spec §5.1)
- Optimization 2: Parallel candidate counting (spec §5.3)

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

### Apriori's limitations (from Zhang & Zhang, 2023)

From the paper (Section 2.3):

1. **Repeated database scans:** Apriori reads the entire database once per level. At 10 levels deep, it reads every transaction 10 times.
2. **Exponential candidate set:** On dense datasets (Chess, Connect), even at 80% support there are 8,632 candidates across 10 levels.
3. **Memory and time for large data:** When the data set exceeds memory capacity, the algorithm performance is severely limited.

---

## Part 3 — The Selected Paper: Zhang & Zhang (2023)

### Full citation

> Xiaoying Zhang and Jian Zhang, **"Analysis and research on library user behavior based on apriori algorithm,"** *Measurement: Sensors*, vol. 27, Art. no. 100802, 2023.
> DOI: [10.1016/j.measen.2023.100802](https://doi.org/10.1016/j.measen.2023.100802)
> **Open access** — CC BY-NC-ND license.

### What the paper does

The paper applies Apriori to analyze library borrowing behavior — which book categories users borrow together — to improve book recommendations and library layout. It proposes two improvements to classical Apriori:

**Improvement 1 — Hash table for frequent itemset storage:**
> "a technique based on a hash table can be used to save frequent item sets in a hash table and use the hash table to find frequent item sets to improve efficiency"

Instead of searching through a list to check if an itemset is frequent (O(n) per lookup), store all frequent itemsets in a hash map for O(1) lookup.

**Improvement 2 — Set compression to reduce candidate itemsets:**
> "set compression technology can be used to combine multiple items into one item to reduce the number of candidate item sets"

During the level-k database scan, hash all (k+1)-sized subsets of frequent items in each transaction into a counting table. Before full support counting of level-(k+1) candidates, prune any candidate whose hash-bucket count is below min_sup. This is called **Direct Hashing and Pruning (DHP)** — the bucket count is a safe upper bound on support, so pruning is correct.

**Result from the paper:** The improved algorithm executes more than 300 itemset evaluations per second on their library dataset and is significantly faster than classical Apriori.

### Why we chose this paper

1. It directly extends Apriori — same structure, same principle, extra pruning layer. One codebase can implement both algorithms sharing most logic.
2. It addresses the paper's explicitly stated limitations of Apriori (scan overhead, candidate explosion).
3. Published 2023 in an Elsevier Measurement journal — peer-reviewed, open access, full PDF available.

### Our implementation of Zhang et al.

We implement both improvements:
- Hash map (`std::unordered_map`) for O(1) frequent itemset storage and lookup
- DHP pruning: build hash table during level-k scan, prune level-(k+1) candidates whose bucket count < min_sup before full counting

For the initial scan (level-1 → level-2 transition), we hash all pairs from each transaction to build H₂, allowing C₂ pruning before full counting.

---

## Part 4 — Our Finding About Zhang et al. on Dense Datasets

### What we observed

On Chess (density 49%) and Connect (density 38%), Zhang et al.'s improved Apriori showed little to no speedup over classical Apriori, and was sometimes slightly slower:

```
Chess, min_sup=80%:
  Classical Apriori  → ~1,000 ms
  Zhang et al.       → ~1,027 ms  (marginal overhead)

Accidents, min_sup=60% (sparser, density 11%):
  Classical Apriori  → ~1,063 ms
  Zhang et al.       → ~XXX ms   (more speedup expected on sparse data)
```

### Why this happens

The DHP pruning works best when many candidates can be filtered before counting. On a dense dataset like Chess:

- Each transaction contains ~37 out of 75 items
- At level k, almost all (k+1)-subsets of frequent items in a transaction ARE genuinely frequent
- So nearly every candidate passes the hash filter — very little pruning occurs
- Meanwhile, hashing C(37, k+1) subsets per transaction adds overhead with no benefit

The Zhang paper's library dataset is **sparse** (10,733 users, each borrowing a small fraction of all book categories). On sparse data, many candidates are infrequent and the hash filter eliminates them cheaply. The mismatch between the paper's domain (library data) and our benchmarks (dense game-state data) explains the performance difference. This is a valid research finding — the paper does not claim to address dense datasets.

---

## Part 5 — Optimization 1: Vertical Tid-Lists

### The problem being solved

Classical Apriori reads the **entire database once per level**. At 13 levels (Chess, 70% support) with 3,196 transactions and 50,053 candidates at peak, this means hundreds of millions of subset-membership checks.

### The idea — flip the database

**Horizontal (normal):** for each transaction, which items are in it.
**Vertical:** for each item, which transactions contain it — stored as a sorted list of transaction IDs (tid-list).

```
Trans 1: { A, B, C }       Item A → { 1, 2, 4, 5 }
Trans 2: { A, B, D }  →    Item B → { 1, 2, 3, 5 }
Trans 3: { B, C, D }       Item C → { 1, 3, 4, 5 }
Trans 4: { A,    C }       Item D → { 2, 3, 5    }
Trans 5: { A, B, C, D}
```

### How it works — intersection replaces scanning

**Classical Apriori** counts {A,B}: reads all 5 transactions checking each one → 5 transaction reads.

**Vertical:** intersects two lists:
```
tid-list(A) = { 1, 2, 4, 5 }
tid-list(B) = { 1, 2, 3, 5 }
              ─────────────
intersection = { 1, 2, 5 }     support = 3     ← never read the database
```

For level 3, reuse the level-2 result:
```
tid-list({A,B}) = { 1, 2, 5 }   ← computed and stored at level 2
tid-list(C)     = { 1, 3, 4, 5 }
∩               = { 1, 5 }       support = 2
```

The database is never touched again after level 1. Lists shrink at every level, making deeper levels progressively cheaper.

### Results

| Dataset  | Sup | Apriori   | Vertical | Speedup | RAM (Apriori→Vertical) |
|----------|-----|-----------|----------|---------|------------------------|
| Chess    | 80% | 1,009 ms  | 40 ms    | **25×** | 4.8 → 59 MB            |
| Connect  | 99% | 2,980 ms  | 78 ms    | **38×** | 5.7 → 120 MB           |
| Accidents| 80% | 75 ms     | 9 ms     | **8×**  | 6.1 → 16 MB            |

**Trade-off:** All tid-lists must be held in RAM simultaneously. On Connect at 99% (61,263 frequent itemsets), this reaches ~120 MB vs ~5 MB for Apriori.

---

## Part 6 — Optimization 2: Parallel Candidate Counting

### The problem being solved

At each level, support counting loops over all candidates and all transactions sequentially — one candidate at a time on one CPU core. With 50,053 candidates × 3,196 transactions at Chess 70%, that is ~160 million checks running on a single core.

### The idea — split candidates across CPU cores

Counting candidate {A,B,C} has no dependency on counting candidate {D,E,F}. They only share read-only access to the database. So we partition candidates across threads:

```
8 cores, 50,000 candidates:
  Core 1 → candidates    1 –  6,250  (reads full DB independently)
  Core 2 → candidates 6,251 – 12,500 (reads full DB independently)
  ...
  Core 8 → candidates 43,751 – 50,000
  All run simultaneously → roughly 8× faster
```

No locks, no shared writes during counting. After all threads finish, counts are merged in O(|Ck|) time.

### Results

| Dataset  | Sup | Apriori   | Parallel (8 threads) | Speedup | RAM overhead |
|----------|-----|-----------|----------------------|---------|-------------|
| Chess    | 80% | 1,009 ms  | 157 ms               | **6.4×** | ~0 MB       |
| Connect  | 99% | 2,980 ms  | 406 ms               | **7.3×** | ~0 MB       |
| Accidents| 80% | 75 ms     | 23 ms                | **3.3×** | ~0 MB       |

---

## Part 7 — Datasets

We used three benchmark datasets from the FIMI repository (http://fimi.uantwerpen.be/data/).

### Chess

**Source:** Chess endgame board positions.

**Actual first row:**
```
1 3 5 7 9 11 13 15 17 19 21 23 25 27 29 31 34 36 38 40 42 44 46 48 50 52 54 56 58 60 62 64 66 68 70 72 74
```
Each number is a feature ID encoding a board attribute. One row = one board position.

**Stats:** 3,196 transactions · 75 items · avg 37 items/transaction · **density 49%**

**Why it's hard:** Every transaction contains nearly half of all items. At 70% support there are 48,731 frequent itemsets across 13 levels. Apriori takes 6.8 seconds.

### Connect

**Source:** Connect-4 game board states.

**Actual first row:**
```
1 4 7 10 13 16 19 22 25 28 31 34 37 40 43 46 49 52 55 58 61 64 67 70 73 76 79 82 85 88 91 94 97 100 ...
```
Each transaction is one complete game state. Items encode board positions.

**Stats:** 7,533 transactions · 114 items · avg 43 items/transaction · **density 38%**

**Why it's hard:** Even at 97% support, 61,263 frequent itemsets. Classical Apriori and Zhang et al. both take ~25 seconds. Only vertical representation is practical below 99%.

### Accidents

**Source:** Belgian traffic accident records.

**Actual first row:**
```
1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31
```
Each transaction is one accident report. Items represent coded attributes (road type, weather, severity, etc.).

**Stats:** 17,507 transactions · 319 items · avg 34 items/transaction · **density 11%**

**Why it's different:** Sparser than Chess/Connect — most attributes are absent from most accidents. Apriori finishes in 1–4 seconds at 60–90% support. Zhang et al.'s DHP pruning should show more benefit here than on the dense datasets.

---

## Part 8 — Full Results

### Correctness verification

All four algorithms produce identical frequent itemset counts at every threshold. Chess at 80% support:

| Algorithm     | Frequent | Candidates | Max Level |
|---------------|----------|------------|-----------|
| Apriori       | 8,227    | 8,632      | 10        |
| Zhang et al.  | 8,227    | 8,632      | 10        |
| Vertical      | 8,227    | 8,632      | 10        |
| Parallel      | 8,227    | 8,632      | 10        |

### Execution time (ms)

**Chess:**

| Algorithm     | 70%    | 75%   | 80%   | 85% | 90% |
|---------------|--------|-------|-------|-----|-----|
| Apriori       | 6,573  | 2,759 | 1,009 | 258 |  46 |
| Zhang et al.  | 6,540  | 2,805 | 1,031 | 287 |  66 |
| Vertical      |   242  |   102 |    40 |  14 |   4 |
| Parallel      |   899  |   332 |   157 |  48 |  14 |

**Connect (ms):**

| Algorithm     | 97%    | 98%    | 99%   |
|---------------|--------|--------|-------|
| Apriori       | 24,574 | 12,957 | 2,980 |
| Zhang et al.  | 24,914 | 13,079 | 3,048 |
| Vertical      |    686 |    334 |    78 |
| Parallel      |  4,157 |  1,918 |   406 |

**Accidents (ms):**

| Algorithm     | 60%   | 70% | 80% | 90% | 95% |
|---------------|-------|-----|-----|-----|-----|
| Apriori       | 1,076 | 304 |  75 |   9 |   3 |
| Zhang et al.  | 1,492 | 447 | 112 |  30 |  22 |
| Vertical      |   103 |  29 |   9 |   3 |   3 |
| Parallel      |   248 |  65 |  23 |   7 |   3 |

### Speedup over classical Apriori

| Dataset  | Sup  | Zhang et al.  | Vertical   | Parallel |
|----------|------|---------------|------------|----------|
| Chess    | 80%  | 1.0× (no gain)| **25×**    | 6.4×     |
| Connect  | 99%  | 1.0× (no gain)| **38×**    | 7.3×     |
| Accidents| 80%  | 0.7× (slower) | **8×**     | 3.3×     |

---

## Part 9 — Key Findings

**Finding 1 — Zhang et al.'s DHP pruning is slower than classical Apriori on all three FIMI datasets.**
On Chess and Connect (dense), no speedup: the hash filter eliminates almost no candidates because nearly every (k+1)-subset of a dense transaction is frequent. On Accidents (sparse), Zhang et al. is 0.7× — actually 43% *slower* — because hashing C(20,3)=1140 subsets per transaction × 17,507 transactions = 20M hash operations per level adds more overhead than the pruning saves. The Zhang paper tested on library data with much shorter transactions, where this overhead is negligible.

**Finding 2 — Vertical tid-lists give the biggest speedup (8–40×).**
Eliminating full database scans by replacing them with set intersections is the single most impactful change. Speedup is largest on Connect (dense, many levels) where Apriori spends most time in repeated scans.

**Finding 3 — Parallel counting is memory-free and consistent (3–8×).**
Roughly proportional to thread count. Overhead dominates at high support where few candidates exist (e.g., Accidents 95% with only ~10 frequent itemsets).

**Finding 4 — Dense datasets expose the limits of hash-based pruning.**
Zhang et al.'s approach and classical Apriori both struggle on Connect at moderate support. Structural representation changes (vertical) are essential for dense data — hash-based pruning alone is insufficient.

**Finding 5 — The support threshold is the biggest lever.**
On Chess, going from 70% to 90% reduces frequent itemsets from 48,731 to 622 (78× fewer). No algorithmic optimization produces this effect. Algorithm choice matters most at a fixed, already-chosen support threshold.

---

## How to Build and Run

```bash
# 1. Build
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j
cd ..

# 2. Download datasets (Chess, Connect, Accidents from FIMI)
bash scripts/download_data.sh

# 3. Run a single experiment
./build/fim_bench <algorithm> <dataset.dat> <min_sup>
# algorithm: apriori | zhang | vertical | parallel
# extra for parallel: num_threads (0 = auto)

# Examples:
./build/fim_bench apriori  data/chess.dat    0.80
./build/fim_bench zhang    data/chess.dat    0.80
./build/fim_bench vertical data/connect.dat  0.97
./build/fim_bench parallel data/accidents.dat 0.60 8

# Output (CSV):
# algo, dataset, min_sup, elapsed_ms, peak_mem_mb, freq_itemsets, candidates, max_level

# 4. Full benchmark sweep (results → results/results.csv)
bash scripts/run_benchmarks.sh

# 5. Print result tables (for report)
python3 scripts/fill_tables.py
```

---

*CS-378 Design and Analysis of Algorithms — Semester 6*
*Implemented in C++17 · Apple M1 Pro (8 cores, 16 GB)*
*Zhang & Zhang (2023): DOI 10.1016/j.measen.2023.100802*
