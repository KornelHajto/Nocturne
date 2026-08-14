# Bloom Filter API Reference

Probabilistic set membership query structure using MurmurHash3 with k independent seeds. Zero-allocation in hot path for insert and query operations.

**Header:** `nocturne/bloom_filter.h`
**Namespace:** `nocturne`

---

## Class: `BloomFilter`

```cpp
class BloomFilter {
public:
    BloomFilter(std::size_t bit_size_bytes, std::uint32_t num_hashes);
    ~BloomFilter() = default;

    // Non-copyable, movable
    BloomFilter(const BloomFilter&) = delete;
    BloomFilter& operator=(const BloomFilter&) = delete;
    BloomFilter(BloomFilter&&) noexcept = default;
    BloomFilter& operator=(BloomFilter&&) noexcept = default;

    void insert(std::span<const std::uint8_t> key);
    [[nodiscard]] bool might_contain(std::span<const std::uint8_t> key) const;
    [[nodiscard]] std::size_t bit_count() const noexcept;
    [[nodiscard]] std::uint32_t num_hashes() const noexcept;
    void clear() noexcept;
};
```

## Constructor

### `BloomFilter(bit_size_bytes, num_hashes)`
Construct a bloom filter with the given bit-array size and number of hash functions.

**Parameters:**
- `bit_size_bytes` — `std::size_t` — Size of the bit array in bytes.
- `num_hashes` — `uint32_t` — Number of hash functions (k).

Both parameters are fixed at construction time and cannot be changed.

**Example:**
```cpp
// 1 MB bloom filter with 7 hash functions
nocturne::BloomFilter filter(1024 * 1024, 7);
```

## Methods

### `insert(key)`
Insert a key into the filter.

**Parameters:**
- `key` — `std::span<const uint8_t>` — Key bytes.

### `might_contain(key)`
Returns true if the key might be in the filter (true positive or false positive). Returns false only if the key is definitely not in the filter.

**Parameters:**
- `key` — `std::span<const uint8_t>` — Key bytes.

**Returns:** `bool` — True if possibly present, false if definitely absent.

### `bit_count()`
Returns the number of bits in the filter.

**Returns:** `std::size_t` — Total bit count.

### `num_hashes()`
Returns the number of hash functions (seeds).

**Returns:** `uint32_t` — Hash count (k).

### `clear()`
Reset all bits to zero, effectively emptying the filter.

## False Positive Rate

The false positive rate depends on the filter size and number of hash functions:
- **Filter size:** Larger filters have lower false positive rates.
- **Hash count:** Optimal k = (m/n) * ln(2), where m is bits and n is expected entries.

**Example:**
```cpp
// For 1 million expected entries at 1% FPR:
// m = -n * ln(p) / (ln(2)^2) ≈ 9.6 MB, k ≈ 7
nocturne::BloomFilter filter(10 * 1024 * 1024, 7);
```
