# Issue #14: Corpus Ingestion Tool

## Status
done

## PR
#23

## Description
CLI tool to walk malware samples and build NDB signature databases.

## Dependencies
- #3 (hash_engine)
- #5 (ndb)

## Implementation
### Files Created
- `tools/corpus_ingest.cpp` — Standalone CLI tool

### Key Decisions
- Uses DirCrawler for directory walking
- SHA-256 hashing via hash_engine
- NDB output via NdbBuilder
- Supports --ext filtering and --threads

### How to Test
```bash
./build/corpus_ingest /path/to/samples -o signatures.ndb --ext exe
```

## Agent Notes
Production tool for building signature databases.
