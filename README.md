# Nocturne

Open-source antivirus engine built for performance and security.

## Features
- Zero-copy memory-mapped scanning
- Lock-free database with atomic hot-swap
- SIMD-accelerated pattern matching
- YARA rule integration
- PE/PE32+ parsing with Authenticode validation

## Building

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

Debug builds include AddressSanitizer and UndefinedBehaviorSanitizer.

## Architecture

See [docs/architecture.md](docs/architecture.md) for detailed design.

## License

MIT
