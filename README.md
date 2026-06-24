# 4gbFile-Sorter

Imagine we have a 4GB file which contains binary data (32-bit integers). 
Oh no! We have to sort all these numbers, but we only have **200MB** of free RAM. 

How can we sort the file within such strict memory limits?

## The Challenge
Common in-memory sorting algorithms (like standard QuickSort or MergeSort) will instantly crash with an `Out of Memory` error because 4GB >> 200MB. 

## The Solution: External Merge Sort
This repository introduces a classic **External Merge Sort** solution implemented in pure C. Instead of trying to fit everything into RAM, the algorithm works in two main phases:

1. **Phase 1 (Chunk Sorting):** We read the huge file in small chunks of 200MB, sort each chunk in memory using highly optimized `qsort()`, and save them as temporary binary files (`chunk_0.bin`, `chunk_1.bin`, etc.).
2. **Phase 2 (K-Way Merge):** We open all temporary files simultaneously and stream them into the final file. To do this efficiently within our 200MB limit, we use a **Min-Heap (Priority Queue)** data structure.

## Performance
* **Memory Complexity:** $O(K)$ where $K$ is the number of chunks (always stays well within the 200MB limit).
* **Time Complexity:** $O(N \log N)$ where $N$ is the total number of integers.

## How to explore?
Check out the source code in `main.c` to see the full implementation of the generator, chunk-sorter, and Min-Heap merging logic.# 4gbFileSorting
