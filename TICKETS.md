# Nocturne — Agent Coordination

This file is the shared memory for all Nocturne subagents.
Agents MUST read this before starting work and update it when done.

## CRITICAL: Agent Workspace Isolation

**Each agent MUST work in its own isolated clone:**
```bash
WORK_DIR="/tmp/nocturne-agent-N"  # where N is the issue number
git clone http://localhost:3000/kornelhajto/nocturne.git "$WORK_DIR"
cd "$WORK_DIR"
git config user.name "kornelhajto"
git config user.email "kornelhajto2004@gmail.com"
```

**Why:** Multiple agents touching the same filesystem causes conflicts.
Each agent gets a clean clone. They only interact via git (push/PR).

## CRITICAL: File Ownership

Each agent ONLY modifies their own files:
- `include/nocturne/your_feature.h`
- `src/core/your_feature.cpp`
- `tests/test_your_feature.cpp`

Shared files (CMakeLists.txt, main.cpp) are modified via file locks in TICKETS.md.

## Merge Order

### Phase 1 ✅ DONE
#1 ✅ #2 ✅ #3 ✅ #4 ✅ #5 ✅ #11 ✅

### Phase 2 (NOW)
#6 Bloom Filter ✅ | #8 PE32 Parser ✅ | #14 Corpus Ingest ✅ | #16 Terminal UI

### Phase 3
#7 RCU Swap | #9 Authenticode | #10 Fuzzing | #12 YARA | #13 Archive

### Phase 4
#15 Benchmarking

## Active Tickets

| Issue | Status | Branch | PR | Files |
|-------|--------|--------|----|-------|
| #1 | done | — | #17 | src/cli/* |
| #2 | done | — | #18 | include/nocturne/stream_reader.h, src/core/stream_reader.cpp |
| #3 | done | — | #19 | include/nocturne/hash_engine.h, src/core/hash_engine.cpp |
| #4 | done | — | #20 | include/nocturne/dir_crawler.h, src/core/dir_crawler.cpp |
| #5 | done | — | #21 | include/nocturne/ndb.h, src/db/ndb.cpp |
| #11 | done | — | — | include/nocturne/simd_matcher.h, src/signatures/simd_matcher.cpp |
| #6 | done | issue-6-bloom-filter | #22 | include/nocturne/bloom_filter.h, src/db/bloom_filter.cpp |
| #7 | pending | — | — | include/nocturne/rcu_swap.h, src/db/rcu_swap.cpp |
| #8 | done | issue-8-pe32-parser | #24 | include/nocturne/pe_parser.h, src/core/pe_parser.cpp |
| #9 | pending | — | — | include/nocturne/authenticode.h, src/core/authenticode.cpp |
| #10 | pending | — | — | tests/fuzz_harness.cpp |
| #12 | pending | — | — | include/nocturne/yara_engine.h, src/signatures/yara_engine.cpp |
| #13 | pending | — | — | include/nocturne/archive.h, src/core/archive.cpp |
| #14 | done | issue-14-corpus-ingest | #23 | tools/corpus_ingest.cpp |
| #15 | pending | — | — | tools/benchmark.cpp |
| #16 | pending | — | — | src/tui/monitor.cpp |

## Shared File Lock

| File | Locked By |
|------|-----------|
| CMakeLists.txt | — |
| src/main.cpp | — |

## Agent Rules

1. **Clone to /tmp/nocturne-agent-N** (own workspace)
2. **Only modify YOUR files** + shared files via lock
3. **Rebase from master** before pushing
4. **Create PR** via Forgejo API
5. **Close your issue** via Forgejo API
6. **Update TICKETS.md** with PR number

## Merge Agent Rules

1. **Merge PRs in tier order** (check dependencies in TICKETS.md)
2. **Use the Forgejo MERGE endpoint** (not close):
```bash
curl -X POST -H "Authorization: token 4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/NUMBER/merge \
  -d '{"Do":"merge"}'
```
HTTP 200 = merged. HTTP 405 = conflict or CI not passing (wait and retry).
**NEVER use PATCH to close a PR that should be merged.**
3. **Close merged issues** via Forgejo API:
```bash
curl -X PATCH -H "Authorization: token 4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/issues/NUMBER \
  -d '{"state":"closed"}'
```
4. **Pull master after each merge** before merging the next
5. **Update TICKETS.md** with merge status
6. **Wait for CI** before merging (check actions/runs status=success)
