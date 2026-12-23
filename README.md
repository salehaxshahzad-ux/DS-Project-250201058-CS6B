#  TurboLane: Endless Car Racing Collison Engine
Data Structures semester project
# TurboLane — Endless Car Racing Collision Engine (209111-Data Structures)

**Student:** Saleha Shahzad | **Reg. No.:** 250201058 | **Section:** CS-06B  
**Course:** 209111-Data Structures (Fall 2026) — Instructor: Hashim Ayub  
**Repository:** `DS-Project-250201058-CS6B` (Release Tag: `v1.0-final`)

## Problem Statement
TurboLane re-engineers a multi-lane console racing game into a spatial collision and query engine over synthetic track objects (`id`, `lane`, `distance`, `type`, `symbol`, `color`) across `N` in `{10,000, 25,000, 50,000, 100,000}`. It compares three from-scratch C++ implementations (without `std::vector`, `std::list`, or `std::map` for core storage) under identical workloads, exporting timing, memory (`RAM_MB`), and comparison logs.

## Data Structures Compared
* **Unsorted Dynamic Array (`src/array_engine.cpp`):** Contiguous heap buffer with doubling resize, swap-with-last removal, and linear scans for nearest/collision checks.
* **Binary Search Tree (`src/bst_engine.cpp`):** Composite key `(distance, lane, id)` tree with iterative insertion, bounded stack traversal, explicit cleanup, and `track_objects_bst.csv` export.
* **Array of Linked Lists (`src/linked_list_engine.cpp`):** 5 lane-indexed buckets storing distance-sorted singly linked lists for localized collision checks and front sweeps.

## Repository Structure
* `src/` — C++ engine source files (`array_engine.cpp`, `bst_engine.cpp`, `linked_list_engine.cpp`)
* `data_scripts/` — Dataset generation / reference scripts
* `benchmarks/` — Exported CSV logs (`benchmark_array.csv`, `benchmark_bst.csv`, `benchmark_linked_list.csv`, `track_objects_bst.csv`)
* `report/` — 6-section technical report PDF (1–5 pages)

## Build & Run (Windows / Dev-C++ TDM-GCC)
1. Open each `.cpp` file in `src/` in Dev-C++ (optionally add `-O2` under Compiler Options for faster BST runs).
2. Compile and run (`F9` / `F11`).
3. Use the interactive menu:
   * `1` — Play live game (1,000 track objects, 1-second start grace period, `A`/`D` or `<-`/`->`, `Q` to quit)
   * `2` — Play live game (100,000 track objects)
   * `3` — Run automated benchmark across `10k, 25k, 50k, 100k` and write CSVs to the working directory (move outputs to `benchmarks/`)

## Summary Benchmark Table
Populate the exact figures from `benchmarks/benchmark_*.csv` after running Option `3`:

| Structure | N | OpsCount | Spawn_ms | MixedOps_ms | RAM_MB | Comparisons |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| UnsortedArray | 10000–100000 | — | — | — | — | — |
| BST | 10000–100000 | — | — | — | — | — |
| LinkedListArray | 10000–100000 | — | — | — | — | — |
