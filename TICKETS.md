# Nocturne — Agent Coordination

This file is the shared memory for all Nocturne subagents.
Agents MUST read this before starting work and update it when done.

## CRITICAL: How to Avoid Conflicts

**SHARED FILES (only one agent modifies at a time):**
- `CMakeLists.txt` — Use the LOCK below. Add YOUR source files only.
- `src/main.cpp` — Use the LOCK below. Add YOUR #include and wiring only.

**YOUR FILES (safe to create freely):**
- `include/nocturne/your_feature.h` — your header
- `src/core/your_feature.cpp` — your implementation
- `tests/test_your_feature.cpp` — your tests

**RULE: Never modify another agent's files. Only touch YOUR files + shared files via the lock.**

## File Lock Protocol

Before modifying CMakeLists.txt or src/main.cpp, you MUST:
1. Check the lock in TICKETS.md
2. If no one holds it, claim it
3. Do your edits
4. Release the lock

If someone holds the lock, WAIT and retry later.

## Merge Order

### Phase 1 (Foundation) ✅ DONE
1. **#1** CLI & Build System ✅ PR #17
2. **#2** Zero-Copy StreamReader ✅ PR #18
3. **#3** Hashing Engine ✅ PR #19
4. **#4** Concurrent Directory Crawler ✅ PR #20

### Phase 2 (Database)
5. **#5** .ndb Binary Layout & Compiler ✅ PR #21
6. **#6** Bloom Filter Lookup Engine — needs #2, #5
7. **#7** Atomic RCU Swap — needs #6

### Phase 3 (Parsers)
8. **#8** PE32/PE32+ Parser — needs #2
9. **#9** Authenticode Extraction — needs #8
10. **#10** Fuzzing Harness — needs #8

### Phase 4 (Signatures)
11. **#11** SIMD Pattern Matcher — needs #2
12. **#12** YARA Integration — needs #2, #11
13. **#13** Archive Unwrapping — needs #2

### Phase 5 (Research)
14. **#14** Corpus Ingestion Tool ✅ PR #23 — needs #3
15. **#15** Differential Benchmarking — needs #13, #14
16. **#16** Terminal UI Monitor — needs #4

## Merge Queue

Tier 1 (DONE): #1 ✅ #2 ✅ #3 ✅ #4 ✅ #5 ✅ #11 ✅
Tier 2 (NOW):  #6 #8 #14 #16
Tier 3:        #7 #9 #10 #12 #13
Tier 4:        #15

## Active Tickets

| Issue | Status | Agent | Branch | PR | Files |
|-------|--------|-------|--------|----|-------|
| #1 | done | — | — | #17 | src/cli/* |
| #2 | done | — | — | #18 | include/nocturne/stream_reader.h, src/core/stream_reader.cpp |
| #3 | done | — | — | #19 | include/nocturne/hash_engine.h, src/core/hash_engine.cpp |
| #4 | done | — | — | #20 | include/nocturne/dir_crawler.h, src/core/dir_crawler.cpp |
| #5 | done | — | — | #21 | include/nocturne/ndb.h, src/db/ndb.cpp |
| #11 | done | — | — | — | include/nocturne/simd_matcher.h, src/signatures/simd_matcher.cpp |
| #6 | pending | — | — | — | include/nocturne/bloom_filter.h, src/db/bloom_filter.cpp |
| #7 | pending | — | — | — | include/nocturne/rcu_swap.h, src/db/rcu_swap.cpp |
| #8 | pending | — | — | — | include/nocturne/pe_parser.h, src/core/pe_parser.cpp |
| #9 | pending | — | — | — | include/nocturne/authenticode.h, src/core/authenticode.cpp |
| #10 | pending | — | — | — | tests/fuzz_harness.cpp |
| #12 | pending | — | — | — | include/nocturne/yara_engine.h, src/signatures/yara_engine.cpp |
| #13 | pending | — | — | — | include/nocturne/archive.h, src/core/archive.cpp |
| #14 | done | — | issue-14-corpus-ingest | #23 | tools/corpus_ingest.cpp |
| #15 | pending | — | — | — | tools/benchmark.cpp |
| #16 | pending | — | — | — | src/tui/monitor.cpp |

## Shared File Lock

| File | Locked By | Since |
|------|-----------|-------|
| CMakeLists.txt | — | — |
| src/main.cpp | — | — |

## Agent Rules

### Before Starting
1. Read TICKETS.md. Check dependencies are merged.
2. `git checkout master && git pull origin master`
3. `git checkout -b issue-N-descriptive-name`
4. Claim your issue and lock shared files in TICKETS.md.

### During Work
5. ONLY modify YOUR files (see Files column above).
6. For shared files (CMakeLists.txt, main.cpp):
   - Claim the lock in TICKETS.md
   - Make your edits
   - Release the lock
7. Commit with descriptive messages.

### Before PR
8. `git fetch origin && git rebase origin/master`
9. Fix conflicts if any (re-read TICKETS.md for shared file state)
10. `git push origin issue-N-branch --force-with-lease`

### After PR
11. Create PR via Forgejo API:
```bash
curl -X POST -H "Authorization: token 4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls \
  -d '{"title":"feat: description (#N)","body":"Closes #N\n\n...","head":"issue-N-branch","base":"master"}'
```
12. Close the issue:
```bash
curl -X PATCH -H "Authorization: token 4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/issues/N \
  -d '{"state":"closed"}'
```
13. Update TICKETS.md with PR number and mark done.
14. Release any locks you hold.

### Merge Protocol
- Orchestrator merges PRs in tier order.
- After merge, orchestrator updates TICKETS.md.
- Next tier agents can start once all previous tier deps are merged.
