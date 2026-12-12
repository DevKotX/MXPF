// Copyright (c) 2026 DevKotX
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {

    enum class OpenFlags : unsigned {
        None = 0,
        Read = 1u << 0,
        Write = 1u << 1,
        Create = 1u << 2,     // create the file if it does not exist
        Truncate = 1u << 3,   // empty the file on open (needs Write)
        Append = 1u << 4,     // every write goes to the end (needs Write)
        Exclusive = 1u << 5,  // with Create: fail if the file already exists
    };

    constexpr OpenFlags operator|(OpenFlags a, OpenFlags b) noexcept {
        return static_cast<OpenFlags>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
    }
    constexpr bool has_flag(OpenFlags set, OpenFlags flag) noexcept {
        return (static_cast<unsigned>(set) & static_cast<unsigned>(flag)) != 0;
    }

    enum class Whence { Begin, Current, End };
    enum class LockMode { Shared, Exclusive };

    #if defined(MXPF_PLATFORM_WINDOWS)
        using NativeFileHandle = void*;
    #else
        using NativeFileHandle = int;
    #endif

    /// An open file. Move-only; closed automatically on destruction.
    /// Unlike iostreams it exposes sync, locking, resizing and exact error codes.
    class MXPF_API File {
        private:
            NativeFileHandle handle_{};
            bool open_ = false;
        public:
            File() noexcept = default;
            File(File&& other) noexcept;
            File& operator=(File&& other) noexcept;
            File(const File&) = delete;
            File& operator=(const File&) = delete;
            ~File();

            /// Opens a file. `permissions` (e.g. 0644) is used only when the file is created,
            /// and is subject to the process umask on UnixLike systems.
            static Result<File> open(const std::string& path, OpenFlags flags, unsigned permissions = 0666);

            /// Reads a whole file (binary-safe).
            static Result<std::string> read_all(const std::string& path);

            /// Replaces `path` atomically: writes a temporary file next to it, syncs it, then renames it.
            /// Readers see either the old or the new content, never a partial file.
            static Result<void> write_atomic(const std::string& path, const void* data, std::size_t size,
                                            unsigned permissions = 0644);

            bool is_open() const noexcept { return open_; }
            NativeFileHandle native_handle() const noexcept { return handle_; }

            /// Reads up to `size` bytes. Returns the number read; 0 means end of file.
            Result<std::size_t> read(void* buffer, std::size_t size);

            /// Reads at an absolute offset without moving the file position.
            Result<std::size_t> read_at(std::uint64_t offset, void* buffer, std::size_t size);

            /// Writes everything (retries partial writes). Returns `size` on success.
            Result<std::size_t> write(const void* data, std::size_t size);

            /// Moves the file position and returns the new absolute position.
            Result<std::uint64_t> seek(std::int64_t offset, Whence whence);

            Result<std::uint64_t> size() const;
            Result<void> resize(std::uint64_t new_size);

            /// Flushes data to the storage device.
            Result<void> sync();

            /// Advisory whole-file lock. With wait=false returns ErrorCode::WouldBlock if already locked.
            /// Released by unlock(), by close(), or when the process exits.
            Result<void> lock(LockMode mode, bool wait = true);
            Result<void> unlock();

            Result<void> close();
    };

}  // namespace mxpf