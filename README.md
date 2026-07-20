# Forensic Evidence Indexer

[![CMake](https://img.shields.io/badge/build-CMake-064F8C?logo=cmake&logoColor=white)](CMakeLists.txt)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/17)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

A native C/C++17, read-only digital-evidence indexing utility. It recursively inventories a selected directory, streams SHA-256 hashing through a bounded producer-consumer queue, detects duplicate evidence, and produces JSON/CSV investigation reports.

It is deliberately a CLI systems project—not an acquisition tool. It does not create forensic disk images, parse file systems below the OS layer, or claim chain-of-custody guarantees. It indexes files visible to the operating system using read-only opens.

## Resume alignment

| Resume claim | Implementation evidence |
| --- | --- |
| C/C++17, POSIX, filesystem traversal | C++17 core; Linux POSIX `stat`/`getpwuid` adapter in `src/posix_metadata.c`; `std::filesystem` traversal that skips symbolic links. |
| Producer-consumer multithreading | Bounded `BlockingQueue`, `mutex`, `condition_variable`, configurable worker pool, and clean queue shutdown. |
| SHA-256 + metadata + duplicates + reports | 64 KiB streaming SHA-256; metadata records; disk-sharded duplicate resolution; `report.json`, `report.csv`, `duplicates.csv`, and `warnings.csv`. |
| 1/2/4/8 benchmarking | `benchmark` re-runs the selected immutable input with each worker count and writes `benchmark.csv`. |
| RAII and memory discipline | RAII streams/locks/threads, bounded path queue, streaming report writes, and 64 on-disk hash partitions so all file records are not retained in RAM. |

## Architecture

```mermaid
flowchart LR
  A[Read-only filesystem enumerator] --> B[Bounded blocking queue]
  B --> C[Hash and metadata workers]
  C --> D[Streaming JSON CSV report writer]
  C --> E[Disk-sharded SHA-256 spool]
  E --> F[Duplicate resolver]
  F --> G[duplicates.csv and final summary]
```

The queue applies backpressure. Reports are written incrementally. Duplicate processing partitions SHA-256 rows on disk, then loads one partition at a time; this avoids holding every indexed file record or every unique digest in memory at once.

## Project layout

```text
include/fei/   Public core interfaces and the blocking queue
src/           CLI, indexer, streaming hash engine, reports, duplicate resolver
tests/         Hash, queue, and end-to-end indexing tests
docs/          Operations, benchmark procedure, ADRs, interview notes
.github/       Linux and Windows CI workflow
```

## Build

Linux requires a C17/C++17 compiler, CMake, and OpenSSL development headers:

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

Windows uses Visual Studio Build Tools and the native BCrypt SHA-256 provider:

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Commands

```bash
evidence_indexer index /evidence/case-001 --threads 8 --out /reports/case-001
evidence_indexer stats /reports/case-001/report.json
evidence_indexer duplicates /reports/case-001
evidence_indexer benchmark /evidence/case-001 --out /reports/case-001-benchmark
```

The report directory must be outside the scan root. This prevents generated reports from being indexed as evidence. `benchmark` assumes the input is not changing between runs; see [benchmark guidance](docs/BENCHMARK.md).

## Requirements

| Platform | Compiler/tooling | SHA-256 backend |
| --- | --- | --- |
| Linux | CMake, C17/C++17 compiler, OpenSSL development headers | OpenSSL EVP |
| Windows | CMake, Visual Studio Build Tools | BCrypt |

## Reports and safeguards

- `report.json` and `report.csv`: metadata, hash status, and final counters.
- `duplicates.csv`: each duplicate associated with the first matching SHA-256 and size.
- `warnings.csv`: permission errors, symlink skips, read failures, and files that changed while being hashed.
- Files are opened only for reading; all symbolic links are skipped to avoid ambiguity and traversal loops.
- The worker rechecks size and modification time after hashing. A changed file is retained as a metadata record but is not reported with a trusted SHA-256.

Operational boundaries and handling guidance are in [docs/OPERATIONS.md](docs/OPERATIONS.md). Design decisions are documented in [docs/adr](docs/adr), and interview discussion prompts are in [docs/INTERVIEW.md](docs/INTERVIEW.md).
