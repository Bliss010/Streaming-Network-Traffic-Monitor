# Iteration 4: Bliss Machado's part

Branch: `bliss-feature/menu-output`
All numbers below come from `docs/bliss_iteration4_runs.txt`, produced by the code in this branch.

---

## 1. What I completed since Iteration 3

| Feature | Status | Files |
|---|---|---|
| Approximate top-k (Count-Min Sketch + fixed candidate list) | Complete, tested | `src/approx_topk.h`, `src/approx_topk.cpp` |
| Benchmark comparing exact counting with the Count-Min Sketch | Complete, run on 3 input sizes | `tools/benchmark.cpp`, `results/benchmark_results.csv` |
| Top-k demo using the menu input checks and `saveResults()` | Complete | `tools/topk_demo.cpp` |
| Tests for the approximate top-k | Complete, 15 checks pass | `tests/test_approx_topk.cpp` |
| CAIDA to CSV converter | Complete (tested on small captures) | `tools/caida_to_csv.py` |

In Iteration 3 the sketch could only estimate the count of a device you typed in, because it does not store device names. I added a small list of k candidate devices next to the sketch, so the approximate side can now report its own top-k list, which is the same output the exact side gives.

---

## 2. Approach B: Count-Min Sketch with a top-k candidate list

**How it works.** The sketch is a table of d rows and w columns of counters, all starting at 0. Each row has its own hash seed. To add a device, we hash its IP once per row and add 1 to that counter. To estimate, we take the smallest of its d counters. Next to the sketch, a list of k candidates keeps the devices with the largest estimates seen so far.

**Data structures and why.**
- *Count-Min Sketch (2D array stored as one array):* fixed memory set by the budget, constant work per record, and it never undercounts, so a busy device is never hidden.
- *Candidate list (array of k entries):* the sketch has no device names, so we need somewhere to keep the names of the likely top devices. A plain array is enough because k is small (10 in our tests), and its size never grows.

**Variables.** n = records, m = distinct devices, d = rows (4), w = counters per row = memory / (4 bytes × d), k = top-k size. Hashing one IP (at most 15 characters) counts as constant time.

**Assumptions.** Counts only go up (no deletions). k is small compared with m. Hash seeds are fixed, so results are repeatable.

**Pseudocode (written before the code).**

```
PROCEDURE TOPK_UPDATE(list, ip, estimate)
    IF list.capacity < 1 THEN RETURN
    smallest <- -1
    FOR i <- 0 TO list.size - 1
        IF list[i].ip = ip THEN
            list[i].count <- estimate          // already a candidate: refresh it
            RETURN
        IF smallest = -1 OR list[i].count < list[smallest].count THEN
            smallest <- i
    IF list.size < list.capacity THEN          // room left
        add (ip, estimate) at position list.size
        list.size <- list.size + 1
    ELSE IF estimate > list[smallest].count THEN
        list[smallest] <- (ip, estimate)       // replace the smallest
END PROCEDURE

PROCEDURE APPROX_COUNT(stream, memoryKB, k)
    CMS_INIT(memoryKB, d = 4)
    create a candidate list with room for k devices
    FOR each record in stream
        CMS_UPDATE(record.src_ip)
        TOPK_UPDATE(list, record.src_ip, CMS_ESTIMATE(record.src_ip))
    RETURN list sorted by count (ties by IP)
END PROCEDURE
```

`CMS_INIT`, `CMS_UPDATE`, `CMS_ESTIMATE`, and `CMS_UPDATE_CONSERVATIVE` are unchanged from Iteration 3.

**Time and space complexity.**

| Operation | Best case | Worst case | Space |
|---|---|---|---|
| `cmsUpdate` / `cmsEstimate` | Θ(d) | Θ(d) | Θ(d·w), fixed |
| `topkUpdate` | Θ(1) (device found first) | Θ(k) | Θ(k), fixed |
| Process n records | Θ(n·d) | Θ(n·(d + k)) | Θ(d·w + k) |
| Sort candidates for output | Θ(k) (already sorted) | Θ(k²) (insertion sort) | Θ(k) |

**Error guarantee.** With w = ⌈e/ε⌉ and d = ⌈ln(1/δ)⌉, each estimate is at most εN too high with probability at least 1 − δ, and never too low.

**Strengths.** Memory is fixed no matter how many devices appear. Work per record is the same for every record. Estimates are never too low.

**Limitations.** Counts can be too high when devices share counters, especially with small memory. The candidate list is a linear scan, so it is only a good choice for small k (a heap with a position index would be better for large k). A device that grows slowly after being pushed out of the list can be missed until it passes the smallest candidate again.

**Why compare it with the exact approach.** Both solve the same task on the same stream: count each device and report the top k. The exact approach gives the correct answer but its memory grows with m. The sketch gives up some accuracy for fixed memory. The exact counts are the answer key we use to measure that loss.

---

## 3. Experimental evaluation

**Datasets.** Synthetic traffic from `tools/make_synthetic.py` (fixed seed 42), the same files used in Iteration 3. Most devices follow a heavy-tailed pattern (a few devices are very busy), and one scanner (10.9.9.9, label 1) contacts many new machines.

| File | Records | Distinct devices |
|---|---|---|
| synthetic_small.csv | 1,000 | 43 |
| synthetic_medium.csv | 10,000 | 213 |
| synthetic_large.csv | 100,000 | 952 |

**Setup.** g++ 13.3 with `-std=c++17 -O2`, Linux, Intel Xeon processor (1 CPU). Each measurement is the average of **5 runs**. Files are short, so each run repeats the full file until at least **1,000,000 records** are processed, and we report the average time per record. The file is read once before timing, so the numbers measure only the data structures. Time is measured with `std::chrono::steady_clock`.

**Exact side used here.** A reference exact counter (`std::unordered_map`) is used as the answer key and for timing until the benchmark is joined with Tapuwa's hash table. Its memory is an estimate: bucket array plus one node per device.

### Time and memory (standard update)

| File | Exact ns/record | CMS 1 KB | CMS 4 KB | CMS 16 KB | CMS 64 KB | Exact memory | CMS memory (16 KB) |
|---|---|---|---|---|---|---|---|
| Small | 10.3 | 64.8 | 65.6 | 64.5 | 70.0 | 3,181 B | 16,934 B |
| Medium | 17.5 | 63.4 | 63.5 | 63.6 | 64.5 | 15,475 B | 16,934 B |
| Large | 17.5 | 63.2 | 63.5 | 63.6 | 63.4 | 68,848 B | 16,934 B |

### Accuracy (average relative error, large file)

| Memory | Standard ARE | Conservative ARE | Max overcount (standard) | Top-10 recall | Undercounts |
|---|---|---|---|---|---|
| 1 KB | 41.52 | 26.59 | 1,241 | 1.00 | 0 |
| 4 KB | 2.85 | 1.74 | 69 | 1.00 | 0 |
| 16 KB | 0.146 | 0.054 | 7 | 1.00 | 0 |
| 64 KB | 0.00002 | 0 | 1 | 1.00 | 0 |

### What the results show

- **Speed:** the exact counter was faster on all three files (10–18 ns vs. about 63 ns per record). The sketch does 4 hashes per update, another 4 for the estimate, and a scan of the 10 candidates, while the exact counter does one hash and one lookup.
- **Memory:** exact memory grew with the number of devices (3.2 KB → 15.5 KB → 68.8 KB). Sketch memory stayed fixed at the chosen budget. On the large file, a 16 KB sketch used about a quarter of the exact counter's memory with a 0.146 average relative error and the correct top 10.
- **Accuracy:** error dropped as memory grew, and grew as the number of devices grew at the same memory. No estimate was ever too low. The conservative update cut error by roughly 35–60%, but was about 40% slower (about 88 vs. 63 ns per record).
- **Top-k:** the top-10 list matched the exact top 10 at every memory size, even at 1 KB. The busiest devices are far ahead of the rest, so overcounting did not change their order.

### Compared with complexity analysis

- *Measured:* sketch time per record stayed flat (about 63 ns) across 1,000 to 100,000 records and across 1–64 KB. *Expected:* Θ(d + k) per record, independent of n and memory. These match.
- *Measured:* exact memory grew roughly in line with distinct devices. *Expected:* Θ(m). These match.
- *Measured:* exact time per record rose from 10.3 to 17.5 ns. *Expected:* Θ(1) average per update. The rise is most likely because the larger table no longer fits in fast cache memory, which the Θ analysis does not model.
- *Theory:* at 16 KB, w = 1,024, so the error bound is about (e / 1,024) × 100,000 ≈ 265 extra counts. *Measured:* the worst overcount was 7, well under the bound.

### Limitations of this evaluation

- The synthetic files have at most 952 devices, so the exact table stays small and the sketch's memory advantage only shows at small budgets. Real CAIDA traffic has far more devices, which is where we expect the sketch to matter most.
- The exact side is a reference counter, not yet Tapuwa's hash table.
- Results come from one machine. Absolute times will differ on other computers, but the trends should hold.

---

## 4. My tests

| Test | Algorithm or feature | Expected result | Actual result | Pass/Fail |
|---|---|---|---|---|
| Hash repeatable and seeds differ | Hash | Same input → same value; different seeds → different values | Matched | Pass |
| Hash spread | Hash | 10,000 keys spread over 100 buckets (each 50–150) | All buckets in range | Pass |
| Invalid sketch settings | CMS | Memory 0, rows 0, memory −5 all rejected | All rejected | Pass |
| Memory budget | CMS | 64 KB sketch uses ≤ 65,536 bytes | 65,536 bytes | Pass |
| Small known counts | CMS | A = 3, B = 2, unseen = 0, clear resets to 0 | Matched | Pass |
| Never undercounts (100,000 records, 1–64 KB) | CMS | Every estimate ≥ exact count | 0 undercounts | Pass |
| Conservative never worse | CMS | Conservative ≤ standard, both ≥ exact | Matched | Pass |
| Error shrinks with memory | CMS | ARE does not rise as memory grows | 41.52 → 2.85 → 0.146 → 0.00002 | Pass |
| Invalid k | Approx top-k | k = 0 and k = −3 rejected | Rejected | Pass |
| Empty list | Approx top-k | Nothing returned | 0 returned | Pass |
| Known counts, k = 3 (tc01 pattern) | Approx top-k | 10.0.0.1 (8), .2 (6), .3 (4) | Matched | Pass |
| k = 100, 5 devices | Approx top-k | All 5 returned, highest first | Matched | Pass |
| Bigger device replaces smallest | Approx top-k | C, A kept; D ignored | Matched | Pass |
| Tie order | Approx top-k | Equal counts sorted by IP | 10.0.0.1 before 10.0.0.9 | Pass |
| Fixed memory | Approx top-k | 10,000 devices, list stays at 10 | Size 10, under 2,000 bytes | Pass |
| Large input top-10 | Approx top-k + benchmark | Same top 10 as exact | Recall 1.00 at 1–64 KB | Pass |
| Invalid menu input | Menu | abc, 42, −1, empty → message | Message each time | Pass |
| Invalid setting in demo | Menu + demo | abc for memory, 0 for k → old values kept | Kept 64 and 10 | Pass |
| Missing file | Demo | "File not found", no crash | Matched | Pass |
| Save to missing folder | Output | Error message, no crash | Matched | Pass |

Totals: hash and CMS tests pass, 15 approximate top-k checks pass, 19 menu and output checks pass.

**How correctness was checked.** Every sketch estimate was compared with an exact count of the same file. For top-k, the approximate list was compared with the exact top-k list. Small cases were worked out by hand.

---

## 5. Demonstrations

**Demo 1: 100,000 records, 64 KB, k = 5**
```
Enter data file: tests/test_data/synthetic_large.csv
memory (KB) set to 64.
k set to 5.
Processed 100000 records (0 bad lines skipped) in 15.9 ms
Memory: sketch 65536 bytes + candidate list 275 bytes
Rank  Device (src IP)   Count
1     10.0.0.1          40308
2     10.0.0.2          15158
3     10.0.0.3          8221
4     10.0.0.4          5102
5     10.9.9.9          4980
Saved results/topk_demo.csv
```
The counts match the exact counts, and the labeled scanner 10.9.9.9 appears in the top 5.

**Demo 2: same file, only 1 KB**
```
memory (KB) set to 1.
Memory: sketch 1024 bytes + candidate list 275 bytes
1     10.0.0.1          40323
2     10.0.0.2          15179
3     10.0.0.3          8300
4     10.0.0.4          5184
5     10.9.9.9          4995
```
With 64 times less memory, every estimate is a little too high (for example 4,995 instead of 4,980), but none is too low and the ranking is the same.

---

## 6. Individual contributions and reflection (Bliss)

**Programming and testing.** I wrote the seeded hash, the Count-Min Sketch (standard and conservative), the menu input checks, `saveResults()`, the new approximate top-k list, the top-k demo, the benchmark, the synthetic data generator, the CAIDA converter, and the 20 shared test cases with their test files. I wrote the tests for my own code: hash and sketch tests, 15 top-k checks, and 19 menu and output checks.

**Role in the comparison.** I built the benchmark that runs both approaches on the same files with the same settings, measured time, memory, error, and top-k recall over 5 runs at three input sizes, and compared the results with the complexity analysis and the sketch's error bound.

**Debugging and code review.** In Iteration 3, I fixed menu input getting stuck on letters (switched to reading whole lines) and made the synthetic files bigger so the tests could show error changing with memory. This iteration, the build instructions inside `benchmark.cpp` triggered a compiler warning because a comment ended in a backslash, so I rewrote that comment. I review Paulina's pull requests.

**Evidence.** Branch `bliss-feature/menu-output`: `src/approx_topk.cpp`, `tools/benchmark.cpp`, `tests/test_approx_topk.cpp`, `results/benchmark_results.csv`, `docs/bliss_iteration4_runs.txt`. [Add pull request and commit links.]

**Compared with my Iteration 2 objectives.**
- *Header and source files:* each part (hash, sketch, top-k, menu, output) has its own `.h` and `.cpp`, so tests and tools can reuse them.
- *Reading large CSV files line by line:* the demo streams 100,000 records without loading the file.
- *Hash collisions and accuracy:* the benchmark shows exactly how collisions raise error as memory shrinks and devices grow.
- *Measuring with `std::chrono`:* done, with repeated runs and averages.
- *Tests with `assert`:* done for every part I wrote.
- *Code review:* reviewing teammates' pull requests.

**One technical decision.** I kept the top-k candidates in a plain array with a linear scan instead of a heap. With k = 10, a scan of 10 entries is cheap and simple, its memory never grows, and it avoids keeping a second index of heap positions in sync. The cost is Θ(k) per update instead of Θ(log k), so for large k a heap would be better.

**What I would improve.** Run the benchmark on CAIDA 2026 traffic, where there are far more devices; join it with Tapuwa's hash table so the exact timings use our own code; replace the linear candidate scan with a heap for large k; and test different sketch depths.

---

## 7. My slides for the presentation

1. Why approximate structures: fixed memory vs. growing memory
2. How the Count-Min Sketch and the top-k candidate list work (one diagram)
3. Complexity: Θ(d + k) per record, Θ(d·w + k) memory
4. Demo: 64 KB vs. 1 KB on 100,000 records
5. Results: error vs. memory table, speed and memory comparison
6. Limitations and next steps (CAIDA, larger k)
