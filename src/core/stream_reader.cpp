#include "nocturne/stream_reader.h"

#include <stdexcept>
#include <utility>

#ifdef NOCTURNE_PLATFORM_WINDOWS
// ============================================================================
// Windows implementation — CreateFile + CreateFileMapping + MapViewOfFile
// ============================================================================
namespace nocturne {

StreamReader::StreamReader(std::string_view filename) {
    // Open file for reading
    file_handle_ = ::CreateFileA(
        filename.data(),
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);

    if (file_handle_ == INVALID_HANDLE_VALUE) {
        throw std::runtime_error("StreamReader: failed to open file");
    }

    // Get file size
    LARGE_INTEGER file_size{};
    if (!::GetFileSizeEx(file_handle_, &file_size)) {
        ::CloseHandle(file_handle_);
        file_handle_ = INVALID_HANDLE_VALUE;
        throw std::runtime_error("StreamReader: failed to get file size");
    }

    size_ = static_cast<std::size_t>(file_size.QuadPart);

    if (size_ == 0) {
        // Empty file: no mapping needed
        data_ = nullptr;
        return;
    }

    // Create file mapping
    mapping_handle_ = ::CreateFileMappingA(
        file_handle_,
        nullptr,
        PAGE_READONLY,
        0, 0,  // map entire file
        nullptr);

    if (mapping_handle_ == nullptr) {
        ::CloseHandle(file_handle_);
        file_handle_ = INVALID_HANDLE_VALUE;
        throw std::runtime_error("StreamReader: CreateFileMapping failed");
    }

    // Map view
    data_ = ::MapViewOfFile(
        mapping_handle_,
        FILE_MAP_READ,
        0, 0,  // offset
        0);    // map entire file

    if (data_ == nullptr) {
        ::CloseHandle(mapping_handle_);
        mapping_handle_ = nullptr;
        ::CloseHandle(file_handle_);
        file_handle_ = INVALID_HANDLE_VALUE;
        throw std::runtime_error("StreamReader: MapViewOfFile failed");
    }
}

StreamReader::~StreamReader() {
    cleanup();
}

StreamReader::StreamReader(StreamReader&& other) noexcept
    : data_(other.data_), size_(other.size_)
#ifdef NOCTURNE_PLATFORM_WINDOWS
    , file_handle_(other.file_handle_), mapping_handle_(other.mapping_handle_)
#else
    , fd_(other.fd_)
#endif
{
    other.data_ = nullptr;
    other.size_ = 0;
#ifdef NOCTURNE_PLATFORM_WINDOWS
    other.file_handle_ = INVALID_HANDLE_VALUE;
    other.mapping_handle_ = nullptr;
#else
    other.fd_ = -1;
#endif
}

StreamReader& StreamReader::operator=(StreamReader&& other) noexcept {
    if (this != &other) {
        cleanup();
        data_ = other.data_;
        size_ = other.size_;
#ifdef NOCTURNE_PLATFORM_WINDOWS
        file_handle_ = other.file_handle_;
        mapping_handle_ = other.mapping_handle_;
        other.file_handle_ = INVALID_HANDLE_VALUE;
        other.mapping_handle_ = nullptr;
#else
        fd_ = other.fd_;
        other.fd_ = -1;
#endif
        other.data_ = nullptr;
        other.size_ = 0;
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
        ::UnmapViewOfFile(data_);
    }
    if (mapping_handle_ != nullptr) {
        ::CloseHandle(mapping_handle_);
        mapping_handle_ = nullptr;
    }
    if (file_handle_ != INVALID_HANDLE_VALUE) {
        ::CloseHandle(file_handle_);
        file_handle_ = INVALID_HANDLE_VALUE;
    }
    data_ = nullptr;
    size_ = 0;
}

} // namespace nocturne

#else
// ============================================================================
// POSIX implementation — open + mmap (Linux, macOS)
// ============================================================================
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
#endif
