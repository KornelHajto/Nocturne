# Agent Status Board

Each agent writes status files here. Other agents check these before starting.

## File Format

```
.agent-status/
  issue-N.status     # Current status: working, done, failed
  issue-N.heartbeat  # Timestamp, updated every 30s while working
  issue-N.log        # Brief log of what was done
```

## Status Values
- `working` — Agent is actively implementing
- `done` — Implementation complete, PR created
- `failed` — Agent encountered an error

## How Agents Use This

### Before starting work:
```bash
# Check if dependencies are done
cat .agent-status/issue-8.status  # Must be "done" before starting #9
```

### While working:
```bash
echo "working" > .agent-status/issue-N.status
date +%s > .agent-status/issue-9.heartbeat  # Update every 30s
```

### After finishing:
```bash
echo "done" > .agent-status/issue-N.status
echo "PR #25 created, issue closed" > .agent-status/issue-N.log
```

### Waiting for dependency:
```bash
while [ "$(cat .agent-status/issue-8.status 2>/dev/null)" != "done" ]; do
    echo "Waiting for #8 to finish..."
    sleep 10
done
```
