#include "nocturne/stream_reader.h"

#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdexcept>
#include <utility>

namespace nocturne {

StreamReader::StreamReader(std::string_view filename) {
    fd_ = ::open(filename.data(), O_RDONLY);
    if (fd_ < 0) {
        throw std::runtime_error("StreamReader: failed to open file");
    }

    struct stat st{};
    if (::fstat(fd_, &st) != 0) {
        ::close(fd_);
        fd_ = -1;
        throw std::runtime_error("StreamReader: failed to stat file");
    }

    size_ = static_cast<std::size_t>(st.st_size);
    if (size_ == 0) {
        // Empty file: no mapping needed
        data_ = nullptr;
        return;
    }

    data_ = ::mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, fd_, 0);
    if (data_ == MAP_FAILED) {
        data_ = nullptr;
        ::close(fd_);
        fd_ = -1;
        throw std::runtime_error("StreamReader: mmap failed");
    }
}

StreamReader::~StreamReader() {
    cleanup();
}

StreamReader::StreamReader(StreamReader&& other) noexcept
    : data_(other.data_), size_(other.size_), fd_(other.fd_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.fd_ = -1;
}

StreamReader& StreamReader::operator=(StreamReader&& other) noexcept {
    if (this != &other) {
        cleanup();
        data_ = other.data_;
        size_ = other.size_;
        fd_ = other.fd_;
        other.data_ = nullptr;
        other.size_ = 0;
        other.fd_ = -1;
    }
    return *this;
}

const uint8_t* StreamReader::data() const noexcept {
    return static_cast<const uint8_t*>(data_);
}

std::size_t StreamReader::size() const noexcept {
    return size_;
}

std::span<const uint8_t> StreamReader::view() const noexcept {
    if (data_) {
        return std::span<const uint8_t>(static_cast<const uint8_t*>(data_), size_);
    }
    return {};
}

void StreamReader::cleanup() noexcept {
    if (data_ && size_ > 0) {
        ::munmap(data_, size_);
    }
    if (fd_ >= 0) {
        ::close(fd_);
    }
    data_ = nullptr;
    size_ = 0;
    fd_ = -1;
}

} // namespace nocturne
