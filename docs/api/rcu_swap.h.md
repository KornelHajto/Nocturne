# RcuSwap / EpochManager API Reference

Lock-free atomic pointer swap with epoch-based reclamation (EBR). Readers enter/exit an epoch, writers defer deletions. Deferred objects are reclaimed once no reader holds a reference from a prior epoch.

**Header:** `nocturne/rcu_swap.h`
**Namespace:** `nocturne`

---

## Class: `EpochManager`

Epoch-based reclamation manager for safe lock-free pointer swaps.

```cpp
class EpochManager {
public:
    EpochManager();
    ~EpochManager();

    template <typename T>
    void defer(T* ptr);

    template <typename T, typename Deleter>
    void defer(T* ptr, Deleter deleter);

    void try_advance();
};
```

### Methods

#### `defer<T>(ptr)`
Record a pointer that should be freed when it is safe. The deleter is called with the pointer once no active reader holds a reference from the epoch in which defer() was called.

#### `defer<T, Deleter>(ptr, deleter)`
Record a pointer with a custom deleter.

#### `try_advance()`
Advance the global epoch and reclaim objects from two epochs ago.

## Class: `EpochGuard`

RAII guard that pins the calling thread to the current epoch for reads. While alive, no deferred deletions from the current or previous epoch will be reclaimed.

```cpp
class EpochGuard {
public:
    explicit EpochGuard(EpochManager& mgr);
    ~EpochGuard();

    // Non-copyable, non-movable
};
```

## Class: `RcuSwap<T>`

Lock-free atomic pointer swap with epoch-based reclamation.

```cpp
template <typename T>
class RcuSwap {
public:
    explicit RcuSwap(T* initial = nullptr);
    ~RcuSwap();

    [[nodiscard]] T* load() const noexcept;
    void store(T* new_ptr);
    [[nodiscard]] T* exchange(T* new_ptr);
    bool compare_exchange_strong(T*& expected, T* new_ptr);
    [[nodiscard]] EpochManager& epoch_manager() noexcept;
};
```

### Methods

#### `load()`
Atomically load the current pointer. The returned pointer is guaranteed safe to dereference for the duration of the enclosing EpochGuard scope.

#### `store(new_ptr)`
Atomically replace the current pointer. The old pointer is deferred for safe reclamation.

#### `exchange(new_ptr)`
Atomically replace and return the old pointer. Caller owns the returned pointer.

#### `compare_exchange_strong(expected, new_ptr)`
Replace if current equals expected. Returns true on success.

## Thread Safety

- Concurrent readers and writers are safe.
- Multiple writers serialize on the global epoch advance.
- Readers must hold an EpochGuard while accessing the pointer.

## Usage

```cpp
#include "nocturne/rcu_swap.h"
#include <vector>

// Reader pattern
nocturne::RcuSwap<std::vector<int>> db;
db.store(new std::vector<int>{1, 2, 3});

// Reader thread
{
    nocturne::EpochGuard guard(db.epoch_manager());
    auto* snap = db.load();
    if (snap) {
        // Safe to dereference snap until guard is destroyed
        for (int v : *snap) {
            std::cout << v << std::endl;
        }
    }
}

// Writer thread
db.store(new std::vector<int>{4, 5, 6});
// Old pointer is deferred for safe reclamation
```

### Custom deleter
```cpp
db.epoch_manager().defer(ptr, [](MyType* p) {
    // Custom cleanup
    p->close();
    delete p;
});
```
