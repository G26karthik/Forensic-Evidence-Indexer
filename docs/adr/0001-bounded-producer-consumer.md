# ADR 0001: bounded producer-consumer pipeline

## Decision

Use one filesystem enumerator, a bounded blocking queue, and configurable hash workers.

## Rationale

An unbounded path vector can consume memory on very large trees. A bounded queue provides backpressure, clean shutdown, and clear state ownership with minimal synchronization.

## Tradeoff

Enumeration can pause when workers are slower. That is intentional: it bounds memory without dropping work.
