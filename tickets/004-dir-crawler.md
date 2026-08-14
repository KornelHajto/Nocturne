# Issue #4: Concurrent Directory Crawler

## Status
done

## PR
#20

## Description
Thread-safe BFS directory walker with configurable thread pool.

## Dependencies
None (foundation issue).

## Implementation
### Files Created
- `include/nocturne/dir_crawler.h` — DirCrawler class
- `src/core/dir_crawler.cpp` — Thread pool + BFS implementation

### Key Decisions
- BFS traversal with shared queue
- std::thread, std::mutex, std::condition_variable
- Extension filtering support
- Skip permission-denied errors gracefully

### How to Test
```bash
./build/nocturne --scan /home --threads 4
```

## Agent Notes
Used by #14 (Corpus Ingest), #16 (Terminal UI).
