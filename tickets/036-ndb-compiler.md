# Issue #36: NDB Signature Compiler — .ndb from YARA

## Status
done

## PR
#47

## Description
Tool to compile YARA rules into .ndb signature database for faster scanning.

## Dependencies
- #5 (NDB), #12 (YARA Engine)

## Implementation
### Files Created
- `tools/ndb_compiler.cpp` — Standalone CLI tool that reads .yar files and compiles to .ndb

### Key Decisions
- Uses YaraEngine to parse YARA rule files
- Serializes compiled rules (name, strings, condition, meta) into binary blobs
- Murmur3 hash of rule name used as NDB entry key
- Rules sorted by category then name for deterministic output
- Supports category extraction from `meta.category` or `--category` override
- Tags extracted from `meta.tags`
- `--validate-only` mode for pre-flight checks
- Reports compilation statistics (files, rules, patterns, errors)

### How to Test
```bash
# Compile rules directory
./build/ndb_compiler rules/ -o signatures.ndb

# Override category
./build/ndb_compiler rules/ -o signatures.ndb --category malware

# Validate without writing
./build/ndb_compiler rules/ --validate-only
```

## Agent Notes
Build requires adding ndb_compiler to CMakeLists.txt:
```cmake
add_executable(ndb_compiler
    tools/ndb_compiler.cpp
    src/signatures/yara_engine.cpp
    src/signatures/simd_matcher.cpp
    src/db/ndb.cpp
    src/core/stream_reader.cpp
)
target_include_directories(ndb_compiler PRIVATE include)
```
