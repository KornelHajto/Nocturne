# DirCrawler API Reference

Concurrent directory crawler with a fixed-size thread pool. Recursively walks directories and invokes a callback for each file found.

**Header:** `nocturne/dir_crawler.h`
**Namespace:** `nocturne`

---

## Class: `DirCrawler`

```cpp
class DirCrawler {
public:
    explicit DirCrawler(unsigned int thread_count = 0);
    ~DirCrawler();

    // Non-copyable, non-movable
    DirCrawler(const DirCrawler&) = delete;
    DirCrawler& operator=(const DirCrawler&) = delete;
    DirCrawler(DirCrawler&&) = delete;
    DirCrawler& operator=(DirCrawler&&) = delete;

    void crawl(std::string_view root,
               const std::function<void(const std::filesystem::path&)>& callback,
               const std::vector<std::string>& extensions = {});
};
```

## Constructor

### `DirCrawler(thread_count)`
Create a crawler with the specified number of worker threads.

**Parameters:**
- `thread_count` — `unsigned int` — Number of worker threads. If 0, uses `std::thread::hardware_concurrency()`.

**Example:**
```cpp
nocturne::DirCrawler crawler(4); // 4 worker threads
```

## Methods

### `crawl(root, callback, extensions)`
Recursively crawl a directory tree, invoking the callback for each file found.

**Parameters:**
- `root` — `std::string_view` — Root directory to start crawling.
- `callback` — `std::function<void(const std::filesystem::path&)>` — Called for each file.
- `extensions` — `std::vector<std::string>` — Optional file extension filter (e.g., `{".exe", ".dll"}`). If empty, all files are processed.

**Blocking:** This method blocks until all files have been processed.

**Example:**
```cpp
#include "nocturne/dir_crawler.h"
#include <iostream>

nocturne::DirCrawler crawler(4);
std::atomic_size_t count{0};

crawler.crawl("/path/to/scan", [&](const std::filesystem::path& p) {
    ++count;
    std::cout << "Found: " << p << std::endl;
});

std::cout << "Total: " << count << " files" << std::endl;
```

### Extension filtering
```cpp
// Only process .exe and .dll files
crawler.crawl("/scan", callback, {".exe", ".dll"});
```

## Thread Safety

- The crawler is not copyable or movable.
- The callback is invoked from multiple threads concurrently. Ensure thread safety in the callback.
- The callback should be quick; heavy processing should be queued separately.
