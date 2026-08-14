# Issue #16: Terminal UI Monitor

## Status
in-progress

## Description
Real-time terminal UI showing scan progress with progress bar.

## Dependencies
- #4 (dir_crawler)

## Implementation
### Files To Create
- `include/nocturne/tui_monitor.h` — TuiMonitor class
- `src/tui/monitor.cpp` — ANSI escape code implementation

### Key Decisions
- ANSI escape sequences (no external deps)
- Progress bar with ETA
- File count and scan speed
- Current file display

## Agent Notes
Provides visual feedback during long scans.
