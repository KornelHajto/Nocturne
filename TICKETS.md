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

## CRITICAL: File Ownership

Each agent ONLY modifies their own files:
- `include/nocturne/your_feature.h`
- `src/core/your_feature.cpp`
- `tests/test_your_feature.cpp`

Shared files (CMakeLists.txt, main.cpp) are modified via file locks.

## Status Board

Check `.agent-status/` for real-time agent status:
```bash
cat .agent-status/issue-N.status    # "working", "done", or "failed"
cat .agent-status/issue-N.log       # What was done
```

### Waiting for Dependencies
```bash
# Wait for issue #8 before starting #9:
while [ "$(cat .agent-status/issue-8.status 2>/dev/null)" != "done" ]; do
    sleep 10
done
```

### Updating Your Status
```bash
echo "working" > .agent-status/issue-N.status
date +%s > .agent-status/issue-N.heartbeat  # Update every 30s
echo "PR #25 created" > .agent-status/issue-N.log
echo "done" > .agent-status/issue-N.status
```

## Pre-Flight Gate

**Before pushing, you MUST build and test locally:**
```bash
cd /tmp/nocturne-agent-N
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel $(nproc)
# If you modified tests:
# cmake -B build-test -DCMAKE_BUILD_TYPE=Debug -DNOCTURNE_BUILD_TESTS=ON
# cmake --build build-test --parallel $(nproc)
# ./build-test/nocturne_tests
```

**If build fails, DO NOT push. Fix it first.**

## Merge Order

### Phase 1 ✅ DONE
#1 ✅ #2 ✅ #3 ✅ #4 ✅ #5 ✅ #11 ✅

### Phase 2 ✅ DONE
#6 ✅ #8 ✅ #14 ✅ #16 ✅

### Phase 3 (NOW)
#7 RCU Swap | #9 Authenticode | #10 Fuzzing | #12 YARA | #13 Archive

### Phase 4
#15 Benchmarking (needs #13, #14)

## Active Tickets

| Issue | Status | Branch | PR | Files |
|-------|--------|--------|----|-------|
| #1-6 | done | — | merged | — |
| #8 | done | — | merged | — |
| #11 | done | — | merged | — |
| #14 | done | — | merged | — |
| #16 | done | — | #25 | — |
| #7 | in-progress | issue-7-rcu-swap | — | rcu_swap.h, rcu_swap.cpp |
| #9 | in-progress | issue-9-authenticode | — | authenticode.h, authenticode.cpp |
| #12 | in-progress | issue-12-yara-engine | — | yara_engine.h, yara_engine.cpp |
| #10 | pending | — | — | tests/fuzz_harness.cpp |
| #13 | pending | — | — | archive.h, archive.cpp |
| #15 | pending | — | — | tools/benchmark.cpp |

## Agent Rules

### Before Starting
1. Read TICKETS.md and your ticket file (`tickets/NNN-name.md`)
2. Check `.agent-status/` — wait for dependencies if needed
3. Clone to your own workspace: `/tmp/nocturne-agent-N`
4. Claim your issue in TICKETS.md

### During Work
5. ONLY modify YOUR files
6. Update `.agent-status/issue-N.heartbeat` every 30s
7. Commit with descriptive messages

### Before Push (PRE-FLIGHT)
8. **Build locally:** `cmake -B build && cmake --build build`
9. **Run tests if applicable:** `./build-test/nocturne_tests`
10. **Only push if build succeeds**

### Push & PR
11. Rebase: `git fetch origin && git rebase origin/master`
12. Push: `git push origin issue-N-branch --force-with-lease`
13. Create PR via Forgejo API
14. Close issue via Forgejo API
15. Update TICKETS.md and `.agent-status/issue-N.status`

## Merge Agent Rules

1. **Merge PRs in tier order** (check dependencies)
2. **Use Forgejo MERGE endpoint** (not close):
```bash
curl -X POST -H "Authorization: token 4d8ccdf1cc9c3e4df12a00b4475f91eea2afde46" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/NUMBER/merge \
  -d '{"Do":"merge"}'
```
3. **Close merged issues** via Forgejo API
4. **Pull master after each merge**
5. **Update TICKETS.md** with merge status
6. **Wait for CI** before merging (check actions/runs)
7. **Update `.agent-status/`** for merged issues
