# Nocturne — Agent Credentials

Each agent has their own Forgejo account. ALL git operations use their credentials.

## Accounts

| Agent | Username | Password | Email |
|-------|----------|----------|-------|
| Shade | shade | nocturne-shade-2024 | shade@nocturne.local |
| Phantom | phantom | nocturne-phantom-2024 | phantom@nocturne.local |
| Specter | specter | nocturne-specter-2024 | specter@nocturne.local |
| Echo | echo | nocturne-echo-2024 | echo@nocturne.local |
| Wraith | wraith | nocturne-wraith-2024 | wraith@nocturne.local |

## Clone Template

```bash
# Replace AGENT and PASSWORD with your credentials
git clone http://AGENT:PASSWORD@localhost:3000/kornelhajto/nocturne.git /tmp/nocturne-AGENT
cd /tmp/nocturne-AGENT

# Set YOUR identity
git config user.name "AGENT"
git config user.email "AGENT@nocturne.local"
```

## Why This Matters

- Commits show YOUR name on Forgejo
- PRs are attributed to YOU
- Code review shows who wrote what
- You can track individual contributions
