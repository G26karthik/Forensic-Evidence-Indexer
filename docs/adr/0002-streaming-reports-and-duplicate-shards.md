# ADR 0002: stream reports and shard duplicate state

## Decision

Stream file reports during processing and write SHA-256 rows to 64 temporary disk shards. Resolve one shard at a time after hashing completes.

## Rationale

Holding every file record and digest in a process-wide vector/map does not scale to large trees. Sharding retains only one partition's duplicate map in memory during resolution.

## Tradeoff

This adds temporary disk I/O and a second duplicate-resolution phase. It avoids an unbounded in-memory index without adding a database dependency.
