#pragma once

#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>

namespace nocturne {

/// Concurrent directory crawler with a fixed-size thread pool.
///
/// Usage:
///   DirCrawler crawler(4);
///   std::atomic_size_t count{0};
///   crawler.crawl("/path/to/scan", [&](const std::filesystem::path& p) {
///       ++count;
///   });
class DirCrawler {
public:
    explicit DirCrawler(unsigned int thread_count = 0);
    ~DirCrawler();

    DirCrawler(const DirCrawler&) = delete;
    DirCrawler& operator=(const DirCrawler&) = delete;
    DirCrawler(DirCrawler&&) = delete;
    DirCrawler& operator=(DirCrawler&&) = delete;

    void crawl(std::string_view root,
               const std::function<void(const std::filesystem::path&)>& callback,
               const std::vector<std::string>& extensions = {});

private:
    void worker(const std::function<void(const std::filesystem::path&)>& callback,
                const std::vector<std::string>& extensions);

    std::vector<std::thread> threads_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<std::filesystem::path> queue_;
    std::atomic_bool done_{false};
    std::atomic_size_t active_dirs_{0};
};

}  // namespace nocturne
