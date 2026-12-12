// Copyright (c) 2026 DevKotX
#include <MXPF/clock.hxx>

#include <cerrno>
#include <ctime>

namespace mxpf {
    namespace {
        Nanoseconds read_clock(clockid_t id) noexcept {
            timespec ts{};
            if (clock_gettime(id, &ts) != 0) return Nanoseconds::zero();
            return std::chrono::seconds(ts.tv_sec) + Nanoseconds(ts.tv_nsec);
        }

    }  // namespace

    Nanoseconds Clock::monotonic() noexcept { return read_clock(CLOCK_MONOTONIC); }

    Nanoseconds Clock::realtime() noexcept { return read_clock(CLOCK_REALTIME); }

    void Clock::sleep_for(Nanoseconds duration) noexcept {
        if (duration <= Nanoseconds::zero()) return;

        constexpr long long kNanosPerSecond = 1'000'000'000;
        timespec request{};
        request.tv_sec = static_cast<time_t>(duration.count() / kNanosPerSecond);
        request.tv_nsec = static_cast<long>(duration.count() % kNanosPerSecond);

        timespec remaining{};
        while (nanosleep(&request, &remaining) != 0 && errno == EINTR) {
            request = remaining;  // woken by a signal: sleep for what is left
        }
    }

}  // namespace mxpf