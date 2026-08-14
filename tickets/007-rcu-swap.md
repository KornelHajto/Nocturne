# Issue #7: Atomic RCU Swap

## Status
pending

## Description
Lock-free database hot-swap using atomic pointer replacement.

## Dependencies
- #6 (bloom_filter)

## Implementation
### Files To Create
- `include/nocturne/rcu_swap.h` — RcuSwap template class
- `src/db/rcu_swap.cpp` — Implementation

### Key Decisions
- Atomic load/store for pointer replacement
- Hazard pointers or epoch-based reclamation
- readers can continue during swap

## Agent Notes
Enables zero-downtime database updates.
