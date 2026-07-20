# Benchmark procedure

Benchmark only an immutable representative evidence copy on the intended storage medium. Do not publish numbers from a different disk, a warm OS cache without disclosure, or a changing source.

```bash
evidence_indexer benchmark /evidence/benchmark-set --out /reports/benchmark-YYYYMMDD
```

The command writes `benchmark.csv` with worker count, files, bytes, elapsed wall time, process CPU time, files/sec, queue high-water mark, and warnings. It runs 1, 2, 4, and 8 workers. Record the CPU model, RAM, OS, filesystem, storage type, source size, file-count distribution, and whether the OS cache was warm.

Do not claim a speedup until the generated CSV supports it. Hashing may be CPU-bound on fast storage and I/O-bound on spinning disks or network shares; 8 workers is not universally faster.
