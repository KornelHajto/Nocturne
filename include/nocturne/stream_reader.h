#pragma once

#include <cstdint>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string_view>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

namespace nocturne {

class StreamReader {
public:
    /// @brief Open and memory-map a file for zero-copy reading.
    /// @param filename Path to the file to open.
    /// @throws std::runtime_error if file cannot be opened or mapped.
    explicit StreamReader(std::string_view filename);

    /// @brief RAII: unmap the file on destruction.
    ~StreamReader();

    // Non-copyable, movable
    StreamReader(const StreamReader&) = delete;
    StreamReader& operator=(const StreamReader&) = delete;
    StreamReader(StreamReader&& other) noexcept;
    StreamReader& operator=(StreamReader&& other) noexcept;

    /// @brief Pointer to the beginning of the mapped region.
    [[nodiscard]] const uint8_t* data() const noexcept;

    /// @brief Size of the mapped region in bytes.
    [[nodiscard]] std::size_t size() const noexcept;

    /// @brief Full span of the mapped region.
    [[nodiscard]] std::span<const uint8_t> view() const noexcept;

    /// @brief Read a value of type T at the given byte offset.
    /// @throws std::out_of_range if the read would go out of bounds.
    template<typename T>
    [[nodiscard]] const T& read(std::size_t offset) const {
        if (offset + sizeof(T) > size_) {
            throw std::out_of_range("StreamReader::read: offset out of range");
        }
        return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(data_) + offset);
    }

private:
    void* data_ = nullptr;
    std::size_t size_ = 0;
    int fd_ = -1;

    void cleanup() noexcept;
};

} // namespace nocturne
