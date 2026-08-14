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

## Merge Queue

Issues in the same tier can run in parallel. Merge must happen in this exact order:

```
TIER 1 (parallel):  #1 ✅  #2 ✅  #3 ✅  #4 ✅
TIER 2 (parallel):  #5     #8     #11    #14   #16
TIER 3 (parallel):  #6     #9     #10    #12   #13
TIER 4 (serial):    #7     #15
```

Merge order within a tier does not matter, but ALL of the previous tier
must be merged before the next tier starts.

## Active Tickets

| Issue | Status | Agent | Branch | PR |
|-------|--------|-------|--------|----|
| #1 | done | agent-1 | issue-1-cli-build | #17 |
| #2 | done | agent-2 | issue-2-stream-reader | #18 |
| #3 | done | agent-3 | issue-3-hashing-engine | #19 |
| #4 | done | agent-4 | issue-4-dir-crawler | #20 |
| #5 | claimed | agent-5 | issue-5-ndb-layout | — |
| #6 | pending | — | — | — |
| #7 | pending | — | — | — |
| #8 | claimed | agent-8 | issue-8-pe32-parser | — |
| #9 | pending | — | — | — |
| #10 | pending | — | — | — |
| #11 | claimed | agent-11 | issue-11-simd-matcher | — |
| #12 | pending | — | — | — |
| #13 | pending | — | — | — |
| #14 | pending | — | — | — |
| #15 | pending | — | — | — |
| #16 | pending | — | — | — |

## Agent Rules

### Before Starting
1. **Read TICKETS.md before starting.** Check if your dependencies are merged.
2. **Rebase from master FIRST:**
   ```bash
   git checkout master && git pull origin master
   git checkout -b issue-N-descriptive-name
   ```
   If your branch already exists:
   ```bash
   git checkout issue-N-descriptive-name
   git rebase master
   ```
3. **Claim your issue** by updating Status to `claimed` with your agent ID.

### During Work
4. **Work on the branch** — do NOT push to master directly.
5. **Commit frequently** with descriptive messages.

### Before PR
6. **Rebase again before pushing:**
   ```bash
   git fetch origin
   git rebase origin/master
   ```
   Fix any conflicts, then:
   ```bash
   git push origin issue-N-descriptive-name --force-with-lease
   ```

### After PR
7. **Create a PR** on Forgejo requesting merge to master.
8. **Update TICKETS.md** with your PR number.
9. **Wait for merge** before starting dependent work.
10. **If blocked**, update Status to `blocked` with reason.

### Forgejo API
```bash
# Create PR
curl -X POST -H "Authorization: token 4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls \
  -d '{"title":"feat: description (#N)","body":"Closes #N\n\n...","head":"issue-N-branch","base":"master"}'

# Merge PR (done by orchestrator)
curl -X POST -H "Authorization: token 4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/NUMBER/merge \
  -d '{"Do":"merge"}'
```
