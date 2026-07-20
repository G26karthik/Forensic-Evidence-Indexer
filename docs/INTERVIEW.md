# Interview notes

- **Why producer-consumer?** Enumeration and hashing have different throughput. The bounded queue lets them overlap while applying backpressure.
- **Why a condition variable?** Workers sleep while no work exists and wake on a push or shutdown; there is no busy polling.
- **Why SHA-256 and a size check?** SHA-256 identifies byte-identical files; size is a low-cost collision safeguard and duplicate-savings value.
- **How are races handled?** Report and spool writers serialize independent output with short mutex scopes. Counters are atomic. The scanner verifies size and mtime before and after hashing to detect source mutation.
- **Why a C POSIX adapter?** It keeps `stat`/`getpwuid` platform details at a small C boundary while the orchestration remains idiomatic C++17.
- **What is the bottleneck?** Storage throughput, CPU hashing, output volume, and duplicate-shard skew. Benchmark on the target storage instead of assuming more threads help.
- **What comes next?** Signed reports, a persistent SQLite evidence index, forensic image readers, Windows ACL ownership, cancellation, and an externally audited chain-of-custody model.
