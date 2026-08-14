# Version API Reference

Nocturne version information macros.

**Header:** `nocturne/version.h`

---

## Macros

| Macro | Value | Description |
|-------|-------|-------------|
| `NOCTURNE_VERSION_MAJOR` | `0` | Major version |
| `NOCTURNE_VERSION_MINOR` | `1` | Minor version |
| `NOCTURNE_VERSION_PATCH` | `0` | Patch version |

## Usage

```cpp
#include "nocturne/version.h"

std::cout << "Nocturne v" << NOCTURNE_VERSION_MAJOR << "."
          << NOCTURNE_VERSION_MINOR << "."
          << NOCTURNE_VERSION_PATCH << std::endl;
// Output: Nocturne v0.1.0
```
