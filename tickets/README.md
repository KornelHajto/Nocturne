# Nocturne Ticket System

Each issue gets its own ticket file in `tickets/`.

## How Agents Use This

### Reading Tickets
Before starting work, read your ticket file:
```bash
cat tickets/006-bloom-filter.md
```

### Writing Tickets
When you finish, update your ticket file with:
- What you implemented
- Files you created/modified
- Key design decisions
- Dependencies you used
- How to test it

### Code References
In your source code, reference the ticket number:
```cpp
// #8: PE32 parser - validates MZ/PE signatures
// #6: Bloom filter lookup for NDB database
```

Other agents can search: `grep -r "#8" src/` to find what Issue #8 implemented.

### Ticket File Format
```markdown
# Issue #N: Title

## Status
pending | in-progress | done

## Description
What this issue implements.

## Dependencies
- #X (what from X is needed)

## Implementation
### Files Created
- `include/nocturne/feature.h`
- `src/core/feature.cpp`

### Key Decisions
- Used mmap for zero-copy access
- etc.

### How to Test
- `./build/nocturne --scan /tmp`

## Agent Notes
Any notes from the agent who implemented this.
```
