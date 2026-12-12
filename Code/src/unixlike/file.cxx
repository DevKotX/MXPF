// Copyright (c) 2026 DevKotX
// Large-file support on 32-bit targets (e.g. armeabi-v7a); must precede system headers.
#ifndef _FILE_OFFSET_BITS
  #define _FILE_OFFSET_BITS 64
#endif

#include <MXPF/file.hxx>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstdlib>
#include <utility>
#include <vector>

#include "internal.hxx"

namespace MXPF {

    using detail::last_error;

    File::File(File&& other) noexcept : handle_(other.handle_), open_(other.open_) {
        other.open_ = false;
    }

    File& File::operator=(File&& other) noexcept {
        if (this != &other) {
            if (open_) ::close(handle_);
            handle_ = other.handle_;
            open_ = other.open_;
            other.open_ = false;
        }
        return *this;
    }

    File::~File() {
        if (open_) ::close(handle_);
    }

    Result<File> File::open(const std::string& path, OpenFlags flags, unsigned permissions) {
        const bool want_read = has_flag(flags, OpenFlags::Read);
        const bool want_write = has_flag(flags, OpenFlags::Write);
        if (!want_write && (has_flag(flags, OpenFlags::Truncate) || has_flag(flags, OpenFlags::Append))) {
            return Error(ErrorCode::InvalidArgument, "Truncate and Append require OpenFlags::Write");
        }

        int posix = O_CLOEXEC;
        if (want_read && want_write) {
            posix |= O_RDWR;
        } else if (want_write) {
            posix |= O_WRONLY;
        } else {
            posix |= O_RDONLY;
        }
        if (has_flag(flags, OpenFlags::Create)) posix |= O_CREAT;
        if (has_flag(flags, OpenFlags::Truncate)) posix |= O_TRUNC;
        if (has_flag(flags, OpenFlags::Append)) posix |= O_APPEND;
        if (has_flag(flags, OpenFlags::Exclusive)) posix |= O_EXCL;

        int fd;
        do {
            fd = ::open(path.c_str(), posix, static_cast<mode_t>(permissions));
        } while (fd < 0 && errno == EINTR);
        if (fd < 0) return last_error();

        File file;
        file.handle_ = fd;
        file.open_ = true;
        return file;
    }

    Result<std::string> File::read_all(const std::string& path) {
        Result<File> opened = File::open(path, OpenFlags::Read);
        if (!opened.ok()) return opened.error();
        File file = std::move(opened).value();

        std::string out;
        Result<std::uint64_t> hint = file.size();
        if (hint.ok() && hint.value() > 0 && hint.value() < (1ull << 31)) {
            out.reserve(static_cast<std::size_t>(hint.value()));
        }

        char buffer[64 * 1024];
        for (;;) {
            Result<std::size_t> n = file.read(buffer, sizeof buffer);
            if (!n.ok()) return n.error();
            if (n.value() == 0) break;
            out.append(buffer, n.value());
        }
        return out;
    }

    Result<void> File::write_atomic(const std::string& path, const void* data, std::size_t size, unsigned permissions) {
        const std::string pattern = path + ".tmp.XXXXXX";
        std::vector<char> tmp_path(pattern.begin(), pattern.end());
        tmp_path.push_back('\0');

        const int raw_fd = ::mkstemp(tmp_path.data());
        if (raw_fd < 0) return last_error();
        detail::UniqueFd fd(raw_fd);
        detail::set_cloexec(fd.get());

        auto fail = [&](Error error) -> Result<void> {
            fd.reset();
            ::unlink(tmp_path.data());
            return error;
        };

        if (::fchmod(fd.get(), static_cast<mode_t>(permissions)) != 0) return fail(last_error());

        Result<std::size_t> written = detail::write_all(fd.get(), data, size);
        if (!written.ok()) return fail(written.error());

        if (::fsync(fd.get()) != 0) return fail(last_error());
        if (::close(fd.release()) != 0) {
            const Error error = last_error();
            ::unlink(tmp_path.data());
            return error;
        }

        if (::rename(tmp_path.data(), path.c_str()) != 0) {
            const Error error = last_error();
            ::unlink(tmp_path.data());
            return error;
        }

        // Best effort: make the rename itself durable.
        const std::size_t slash = path.find_last_of('/');
        const std::string dir = slash == std::string::npos ? "." : (slash == 0 ? "/" : path.substr(0, slash));
        detail::UniqueFd dir_fd(::open(dir.c_str(), O_RDONLY | O_CLOEXEC));
        if (dir_fd.valid()) {
            const int ignored = ::fsync(dir_fd.get());
            (void)ignored;
        }
        return {};
    }

    Result<std::size_t> File::read(void* buffer, std::size_t size) {
        for (;;) {
            const ssize_t n = ::read(handle_, buffer, size);
            if (n >= 0) return static_cast<std::size_t>(n);
            if (errno != EINTR) return last_error();
        }
    }

    Result<std::size_t> File::read_at(std::uint64_t offset, void* buffer, std::size_t size) {
        for (;;) {
            const ssize_t n = ::pread(handle_, buffer, size, static_cast<off_t>(offset));
            if (n >= 0) return static_cast<std::size_t>(n);
            if (errno != EINTR) return last_error();
        }
    }

    Result<std::size_t> File::write(const void* data, std::size_t size) {
        return detail::write_all(handle_, data, size);
    }

    Result<std::uint64_t> File::seek(std::int64_t offset, Whence whence) {
        int w = SEEK_SET;
        if (whence == Whence::Current) w = SEEK_CUR;
        if (whence == Whence::End) w = SEEK_END;
        const off_t pos = ::lseek(handle_, static_cast<off_t>(offset), w);
        if (pos < 0) return last_error();
        return static_cast<std::uint64_t>(pos);
    }

    Result<std::uint64_t> File::size() const {
        struct stat st;
        if (::fstat(handle_, &st) != 0) return last_error();
        return static_cast<std::uint64_t>(st.st_size);
    }

    Result<void> File::resize(std::uint64_t new_size) {
        if (::ftruncate(handle_, static_cast<off_t>(new_size)) != 0) return last_error();
        return {};
    }

    Result<void> File::sync() {
        if (::fsync(handle_) != 0) return last_error();
        return {};
    }

    Result<void> File::lock(LockMode mode, bool wait) {
        int op = mode == LockMode::Shared ? LOCK_SH : LOCK_EX;
        if (!wait) op |= LOCK_NB;
        for (;;) {
            if (::flock(handle_, op) == 0) return {};
            if (errno != EINTR) return last_error();
        }
    }

    Result<void> File::unlock() {
        if (::flock(handle_, LOCK_UN) != 0) return last_error();
        return {};
    }

    Result<void> File::close() {
        if (!open_) return {};
        open_ = false;
        // After EINTR the descriptor state is unspecified; retrying could close another thread's fd.
        if (::close(handle_) != 0 && errno != EINTR) return last_error();
        return {};
    }

}  // namespace mxpf