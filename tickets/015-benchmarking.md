# Issue #15: Differential Benchmarking

## Status
pending

## Description
Performance benchmarking suite for comparing scanner configurations.

## Dependencies
- #13 (archive)
- #14 (corpus_ingest)

## Implementation
### Files To Create
- `tools/benchmark.cpp` — Benchmarking tool

### Key Decisions
- Measure scan time, memory usage, throughput
- Compare SIMD vs scalar paths
- Generate comparison reports

## Agent Notes
Validates performance claims.
