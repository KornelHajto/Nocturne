# Nocturne

Open-source antivirus engine built for performance and security.

## Features

- Zero-copy memory-mapped scanning
- Lock-free database with atomic hot-swap
- SIMD-accelerated pattern matching (AVX2/NEON)
- YARA rule integration
- PE/PE32+ parsing with Authenticode validation
- Archive extraction with recursive unwrapping
- Multi-format output (Text, JSON, CSV)

## Building

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

Debug builds include AddressSanitizer and UndefinedBehaviorSanitizer:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j$(nproc)
```

## Usage

```bash
# Scan a file
./build/nocturne /path/to/file.exe

# Scan a directory with a signature database
./build/nocturne --db signatures.ndb /path/to/scan/

# JSON output
./build/nocturne --format json --db signatures.ndb /path/to/scan/
```

## Documentation

- **[User Guide](docs/guides/user-guide.md)** — Installation, usage, configuration
- **[Developer Guide](docs/guides/developer-guide.md)** — Architecture, contributing, code style
- **[API Reference](docs/api/)** — Documentation for all public headers
- **[Examples](docs/examples/)** — Usage examples for each component
- **[Changelog](docs/CHANGELOG.md)** — Release history
- **[Architecture](docs/architecture.md)** — System design overview

### Generating Documentation

```bash
make docs
```

## Architecture

See [docs/architecture.md](docs/architecture.md) for detailed design.

### Components

| Component | Phase | Description |
|-----------|-------|-------------|
| StreamReader | 1 | Memory-mapped zero-copy file I/O |
| HashEngine | 1 | SHA-256 and Murmur3 hash functions |
| NDB Database | 2 | Binary hash signature database |
| Bloom Filter | 2 | Probabilistic set membership |
| PE Parser | 3 | Zero-copy PE32/PE32+ executable parser |
| Authenticode | 3 | PE signature extraction |
| SIMD Matcher | 4 | AVX2/NEON-accelerated pattern matching |
| YARA Engine | 4 | Rule-based pattern matching |
| RcuSwap | 5 | Lock-free atomic pointer swap |
| DirCrawler | 5 | Concurrent directory walker |
| Archive Extractor | 6 | ZIP archive extraction |
| Scan Result Writer | 7 | Multi-format output |
| TUI Monitor | 7 | Terminal progress display |

## Testing

```bash
cmake -B build -DNOCTURNE_BUILD_TESTS=ON
cmake --build build -j$(nproc)
cd build && ctest --output-on-failure
```

## License

MIT
