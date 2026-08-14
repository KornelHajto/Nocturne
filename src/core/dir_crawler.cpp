#include "nocturne/dir_crawler.h"

#include <algorithm>

namespace nocturne {

DirCrawler::DirCrawler(unsigned int thread_count) {
    if (thread_count == 0) {
        thread_count = std::max(1u, std::thread::hardware_concurrency());
    }
    threads_.reserve(thread_count);
}

DirCrawler::~DirCrawler() {
    done_.store(true, std::memory_order_release);
    cv_.notify_all();
    for (auto& t : threads_) {
        if (t.joinable()) {
            t.join();
        }
    }
}

void DirCrawler::crawl(
        std::string_view root,
        const std::function<void(const std::filesystem::path&)>& callback,
        const std::vector<std::string>& extensions) {

    done_.store(false, std::memory_order_release);
    active_dirs_.store(0, std::memory_order_release);
    {
        std::lock_guard lk(mutex_);
        while (!queue_.empty()) queue_.pop();
    }

    {
        std::error_code ec;
        const auto status = std::filesystem::status(root, ec);
        if (ec || !std::filesystem::is_directory(status)) {
            done_.store(true, std::memory_order_release);
            cv_.notify_all();
            return;
        }
    }
    {
        std::lock_guard lk(mutex_);
        queue_.emplace(root);
    }
    active_dirs_.store(1, std::memory_order_release);

    const unsigned int n = std::max(1u,
        static_cast<unsigned int>(threads_.capacity()));

    for (unsigned int i = threads_.size(); i < n; ++i) {
        threads_.emplace_back(&DirCrawler::worker, this,
                              std::cref(callback), std::cref(extensions));
    }

    for (;;) {
        if (active_dirs_.load(std::memory_order_acquire) == 0 &&
            queue_.empty()) {
            break;
        }
        std::this_thread::yield();
    }

    done_.store(true, std::memory_order_release);
    cv_.notify_all();

    for (auto& t : threads_) {
        if (t.joinable()) {
            t.join();
        }
    }
    threads_.clear();
}

void DirCrawler::worker(
        const std::function<void(const std::filesystem::path&)>& callback,
        const std::vector<std::string>& extensions) {

    std::unordered_set<std::string> ext_set(extensions.begin(),
                                            extensions.end());

    for (;;) {
        std::filesystem::path dir;

        {
            std::unique_lock lk(mutex_);
            cv_.wait(lk, [this] {
                return done_.load(std::memory_order_acquire) || !queue_.empty();
            });

            if (queue_.empty()) {
                return;
            }

            dir = std::move(queue_.front());
            queue_.pop();
        }

        std::error_code ec;
        for (const auto& entry :
             std::filesystem::directory_iterator(
                 dir,
                 std::filesystem::directory_options::skip_permission_denied,
                 ec)) {

            if (ec) continue;

            if (entry.is_directory(ec)) {
                if (!ec) {
                    {
                        std::lock_guard lk(mutex_);
                        queue_.push(entry.path());
                    }
                    active_dirs_.fetch_add(1, std::memory_order_acq_rel);
                }
                continue;
            }

            if (!entry.is_regular_file(ec) || ec) continue;

            if (!ext_set.empty()) {
                const auto ext = entry.path().extension().string();
                if (ext_set.find(ext) == ext_set.end()) {
                    continue;
                }
            }

            callback(entry.path());
        }

        active_dirs_.fetch_sub(1, std::memory_order_acq_rel);
    }
}

}  // namespace nocturne
