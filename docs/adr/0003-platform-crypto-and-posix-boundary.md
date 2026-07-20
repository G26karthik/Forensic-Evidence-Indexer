# ADR 0003: native crypto and a C POSIX boundary

## Decision

Use OpenSSL EVP SHA-256 on Linux and Windows BCrypt on Windows. Keep Linux `stat`/`getpwuid` access in a small C17 adapter.

## Rationale

Both cryptographic implementations are established native platform/library choices. The C adapter makes the POSIX dependency explicit and keeps the C++ indexing flow portable.

## Tradeoff

Windows owner metadata is deferred until an ACL adapter is introduced. Linux `ctime` is correctly exposed as metadata-change time, not a fictional creation time.
