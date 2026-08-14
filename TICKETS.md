# Nocturne — Agent Coordination

## 🌙 The Team

| Agent | Forgejo User | Role | Avatar |
|-------|-------------|------|--------|
| **EVA** | `eva` | Orchestrator — coordinates all agents, manages merge queue | 🔴 |
| **Shade** | `shade` | Code Builder — implements features, writes code | 🔵 |
| **Wraith** | `wraith` | Merge Agent — merges PRs via Forgejo API, resolves conflicts | 🟣 |
| **Phantom** | `phantom` | Code Reviewer — reviews PRs, checks quality, security | 🟢 |
| **Specter** | `specter` | Test Runner — runs tests, validates builds, CI | 🟡 |
| **Echo** | `echo` | Doc Writer — writes docs, updates tickets, changelog | 🔴 |
| **Cipher** | `cipher` | Security Scanner — scans for vulnerabilities, lint | 🟢 |

## Dashboard
Open `dashboard.html` in a browser to see the Jira-style board.

## Agent Rules

### Workspace Isolation
Each agent clones to their own directory:
```bash
WORK_DIR="/tmp/nocturne-agent-N"
git clone http://localhost:3000/kornelhajto/nocturne.git "$WORK_DIR"
cd "$WORK_DIR"
git config user.name "kornelhajto"
git config user.email "kornelhajto2004@gmail.com"
```

### Status Board
```bash
echo "working" > .agent-status/issue-N.status
date +%s > .agent-status/issue-N.heartbeat
echo "PR #25 created" > .agent-status/issue-N.log
echo "done" > .agent-status/issue-N.status
```

### Dependency Waiting
```bash
while [ "$(cat .agent-status/issue-8.status 2>/dev/null)" != "done" ]; do
    sleep 10
done
```

### Pre-Flight Gate
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel $(nproc)
# Only push if build succeeds
```

### File Ownership
Each agent ONLY modifies their own files. See ticket files for details.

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

| Issue | Status | Agent | Branch | PR | Files |
|-------|--------|-------|--------|----|-------|
| #1-6 | done | — | — | merged | — |
| #8 | done | — | — | merged | — |
| #11 | done | — | — | merged | — |
| #14 | done | — | — | merged | — |
| #16 | done | — | — | #25 | — |
| #7 | in-progress | Shade | issue-7-rcu-swap | — | rcu_swap.h, rcu_swap.cpp |
| #9 | in-progress | Specter | issue-9-authenticode | — | authenticode.h, authenticode.cpp |
| #12 | in-progress | Phantom | issue-12-yara-engine | — | yara_engine.h, yara_engine.cpp |
| #10 | pending | — | — | — | tests/fuzz_harness.cpp |
| #13 | pending | — | — | — | archive.h, archive.cpp |
| #15 | pending | — | — | — | tools/benchmark.cpp |

## Merge Agent Rules (Wraith)

1. Merge PRs in tier order via Forgejo MERGE endpoint:
```bash
curl -X POST -H "Authorization: token TOKEN" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/NUMBER/merge \
  -d '{"Do":"merge"}'
```
2. Close merged issues via Forgejo API
3. Pull master after each merge
4. Wait for CI before merging
5. Update TICKETS.md and .agent-status/
