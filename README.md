# Binary Similarity Engine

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

## Performance

- Parallel binary analysis and pairwise comparison
- Memory-mapped file access
- Reusable worker threads
- Non-owning memory views using `std::span`
- RAII-based resource management
- Move semantics
