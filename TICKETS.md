# Nocturne — Agent Coordination

This file is the shared memory for all Nocturne subagents. 
Agents MUST read this before starting work and update it when done.

## Merge Order

The following issues MUST be merged in this order (dependency chain):

### Phase 1 (Foundation)
1. **#1** CLI & Build System — foundation for everything
2. **#2** Zero-Copy StreamReader — needed by #6, #8, #11
3. **#3** Hashing Engine — needed by #5, #14
4. **#4** Concurrent Directory Crawler — needed by scanner

### Phase 2 (Database)
5. **#5** .ndb Binary Layout & Compiler — needs #3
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
14. **#14** Corpus Ingestion Tool — needs #3
15. **#15** Differential Benchmarking — needs #13, #14
16. **#16** Terminal UI Monitor — needs #4

## Active Tickets

| Issue | Status | Agent | Branch | PR |
|-------|--------|-------|--------|----|
| #1 | done | agent-1 | issue-1-cli-build | #17 |
| #2 | done | agent-2 | issue-2-stream-reader | #18 |
| #3 | done | agent-3 | issue-3-hashing-engine | #19 |
| #4 | done | agent-4 | issue-4-dir-crawler | #20 |
| #5 | pending | — | — | — |
| #6 | pending | — | — | — |
| #7 | pending | — | — | — |
| #8 | pending | — | — | — |
| #9 | pending | — | — | — |
| #10 | pending | — | — | — |
| #11 | pending | — | — | — |
| #12 | pending | — | — | — |
| #13 | pending | — | — | — |
| #14 | pending | — | — | — |
| #15 | pending | — | — | — |
| #16 | pending | — | — | — |

## Agent Rules

1. **Read TICKETS.md before starting.** Check if your dependencies are merged.
2. **Claim your issue** by updating Status to `claimed` with your agent ID.
3. **Create a feature branch** named `issue-N-descriptive-name`.
4. **Work on the branch** — do NOT push to master directly.
5. **Open a PR** when done, requesting merge to master.
6. **Update TICKETS.md** with your PR number.
7. **Wait for EVA (orchestrator) to merge** before starting dependent work.
8. **If blocked**, update Status to `blocked` with reason.
