// Copyright (c) 2026 DevKotX
#pragma once

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <optional>

#include <MXPF/clock.hxx>
#include <MXPF/error.hxx>

namespace MXPF::detail {

    /// Error built from the current errno.
    inline Error last_error() { return Error::from_native(errno); }

    /// Owns a POSIX file descriptor (closes it on destruction).
    class UniqueFd {
        private:
            int fd_ = -1;
        public:
            UniqueFd() noexcept = default;
            explicit UniqueFd(int fd) noexcept : fd_(fd) {}
            UniqueFd(UniqueFd&& other) noexcept : fd_(other.release()) {}
            UniqueFd& operator=(UniqueFd&& other) noexcept {
                if (this != &other) reset(other.release());
                return *this;
            }
            UniqueFd(const UniqueFd&) = delete;
            UniqueFd& operator=(const UniqueFd&) = delete;
            ~UniqueFd() { reset(); }

            int get() const noexcept { return fd_; }
            bool valid() const noexcept { return fd_ >= 0; }
            int release() noexcept {
                const int fd = fd_;
                fd_ = -1;
                return fd;
            }
            void reset(int fd = -1) noexcept {
                if (fd_ >= 0) ::close(fd_);
                fd_ = fd;
            }
    };

    inline Result<void> set_cloexec(int fd) {
        const int flags = ::fcntl(fd, F_GETFD);
        if (flags < 0 || ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC) < 0) return last_error();
        return {};
    }

    inline Result<void> set_nonblocking(int fd, bool enable) {
        const int flags = ::fcntl(fd, F_GETFL);
        if (flags < 0) return last_error();
        const int wanted = enable ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK);
        if (wanted != flags && ::fcntl(fd, F_SETFL, wanted) < 0) return last_error();
        return {};
    }

    /// write() until everything is written (handles partial writes and EINTR).
    inline Result<std::size_t> write_all(int fd, const void* data, std::size_t size) {
        const char* p = static_cast<const char*>(data);
        std::size_t done = 0;
        while (done < size) {
            const ssize_t n = ::write(fd, p + done, size - done);
            if (n < 0) {
            if (errno == EINTR) continue;
            return last_error();
            }
            done += static_cast<std::size_t>(n);
        }
        return done;
    }

    /// Waits until `fd` is ready for `events`. Returns a Timeout error when the
    /// timeout expires first (no timeout = wait forever).
    inline Result<void> wait_fd(int fd, short events, std::optional<Nanoseconds> timeout) {
        const Nanoseconds deadline = timeout ? Clock::monotonic() + *timeout : Nanoseconds::zero();
        for (;;) {
            int ms = -1;
            if (timeout) {
            const Nanoseconds remaining = deadline - Clock::monotonic();
            if (remaining <= Nanoseconds::zero()) {
                ms = 0;
            } else {
                const long long rounded_up = (remaining.count() + 999'999) / 1'000'000;
                ms = static_cast<int>(std::min<long long>(rounded_up, INT_MAX));
            }
            }
            pollfd p{fd, events, 0};
            const int rc = ::poll(&p, 1, ms);
            if (rc > 0) return {};
            if (rc == 0) return Error(ErrorCode::Timeout, "operation timed out");
            if (errno != EINTR) return last_error();
        }
    }
}  // namespace mxpf::detail