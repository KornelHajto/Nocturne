# Nocturne — Agent Workflow

## 🌙 The Team

| Agent | Role | Forgejo | Clone URL |
|-------|------|---------|-----------|
| **EVA** | Orchestrator | `eva` | — |
| **Shade** | Coder #1 | `shade` | `http://shade:nocturne-shade-2024@localhost:3000/kornelhajto/nocturne.git` |
| **Phantom** | Coder #2 | `phantom` | `http://phantom:nocturne-phantom-2024@localhost:3000/kornelhajto/nocturne.git` |
| **Specter** | Coder #3 | `specter` | `http://specter:nocturne-specter-2024@localhost:3000/kornelhajto/nocturne.git` |
| **Echo** | Reviewer | `echo` | `http://echo:nocturne-echo-2024@localhost:3000/kornelhajto/nocturne.git` |
| **Wraith** | Merger | `wraith` | `http://wraith:nocturne-wraith-2024@localhost:3000/kornelhajto/nocturne.git` |
| **Cipher** | Security Scanner | `cipher` | — |

## 🔄 Workflow

```
1. Coder picks up ticket from TODO
2. Coder clones repo with THEIR credentials
3. Coder implements feature
4. Coder creates PR (attributed to them on Forgejo)
5. Reviewer reviews the PR
6. If LGTM → Merger merges
7. If changes needed → goes back to Coder
```

### Step 1: Coder Picks Up Ticket
```bash
# Coder clones with their own credentials
git clone http://shade:nocturne-shade-2024@localhost:3000/kornelhajto/nocturne.git /tmp/nocturne-shade
cd /tmp/nocturne-shade
git checkout -b issue-N-feature
```

### Step 2: Coder Implements
```bash
# Work on feature, commit with their name
git config user.name "Shade"
git config user.email "shade@nocturne.local"
# ... implement ...
git add .
git commit -m "feat: description (#N)"
```

### Step 3: Coder Creates PR
```bash
git push origin issue-N-feature
# Create PR via Forgejo API
curl -X POST -H "Authorization: token TOKEN" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls \
  -d '{"title":"feat: description (#N)","body":"Closes #N","head":"issue-N-feature","base":"master"}'
```

### Step 4: Reviewer Reviews
```bash
# Reviewer checks the PR
curl -H "Authorization: token TOKEN" http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/N

# If approved — add LGTM comment
curl -X POST -H "Authorization: token TOKEN" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/N/comments \
  -d '{"body":"LGTM ✅ — reviewed by Echo"}'

# If changes needed — add comment
curl -X POST ... -d '{"body":"Please fix: ..."}'
```

### Step 5: Merger Merges
```bash
# Only merge if reviewer approved
curl -X POST -H "Authorization: token TOKEN" \
  -H "Content-Type: application/json" \
  http://localhost:3000/api/v1/repos/kornelhajto/nocturne/pulls/N/merge \
  -d '{"Do":"merge"}'
```

## 📋 Ticket System

Tickets are in `tickets/` directory. Each ticket has:
- Status: pending, in-progress, review, done
- Assigned coder
- PR number
- Review status

## 🎯 Dashboard

Open http://localhost:4545/dashboard to see:
- All tickets and their status
- Which agent is working on what
- CI/CD status
- Activity feed
