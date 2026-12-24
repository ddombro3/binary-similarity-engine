# Binary Similarity Engine

> **Work in Progress:** This project is under active development. Current functionality focuses on offline static binary analysis and similarity detection. Further optimization, platform support, and automated security features are planned.

## Future Goals

- **Performance Optimization:** Aggressively optimize feature extraction, similarity calculations, memory usage, and multithreaded execution through benchmarking, SIMD, and compiler-level optimizations. Currently adding CUDA kernels to offload some of the heavy work.
- **Automated Baseline Acquisition:** Securely download and verify trusted, clean reference binaries and OS images corresponding to the user's operating system for automated integrity and tamper comparisons.
- **Expanded Windows Support:** Improve Windows compatibility, PE parsing, and cross-platform binary analysis.
- **Automated Threat Detection:** Compare local binaries against trusted baselines to identify suspicious modifications and potential malware variants.
- **Notification System:** Implement configurable alerts for detected binary tampering, suspicious similarities, and integrity violations.
- **Scalability:** Further optimize large-scale binary corpus processing, parallel comparisons, and resource utilization.

## Overview

A high-performance C++23 malware similarity and binary tamper analysis engine designed for offline static binary analysis.

## Use Cases

- Malware variant identification
- Binary tamper detection
- Offline security analysis and investigations
- Binary classification and similarity assessment
- Large-scale binary corpus analysis

## Core Components

- **Memory-Mapped I/O:** Uses POSIX `mmap()` for efficient file access without explicit buffer copying.
- **Feature Extraction:** Extracts statistical, sequential, and structural characteristics from binaries.
- **Binary Parsing:** Supports ELF and PE executable formats.
- **Similarity Engine:** Combines cosine and Jaccard similarity to identify related binaries.
- **Thread Pool:** Fixed-size worker pool for parallel feature extraction and pairwise comparisons.
- **Command-Line Interface:** Supports individual binary analysis, direct comparison, and batch processing.

## Extracted Metrics

- File size
- Shannon entropy
- Byte-frequency histogram
- Printable strings
- Byte n-grams
- Binary format
- Section count
- Executable section count

## Similarity Metrics

- **Cosine Similarity:** Measures similarity between byte-frequency distributions.
- **Jaccard Similarity:** Measures overlap between unique byte n-grams.
- **Combined Similarity:** Equally weighted average of cosine and Jaccard similarity.

Unlike traditional cryptographic hashing, feature-based similarity allows potentially related binaries to be identified even when their contents differ.

## Technologies

- C++23
- POSIX / Linux
- Clang / LLVM
- CMake
- Ninja
- CUDA 13.5.1

## Performance

- Parallel binary analysis and pairwise comparison
- Memory-mapped file access
- Reusable worker threads
- Non-owning memory views using `std::span`
- RAII-based resource management
- Move semantics
