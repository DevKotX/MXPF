// Copyright (c) 2026 DevKotX
#pragma once

#include <chrono>

#include <MXPF/export.hxx>

namespace MXPF {

    using Nanoseconds = std::chrono::nanoseconds;

    class MXPF_API Clock {
        public:
            Clock() = delete;

            /// Time since an arbitrary fixed point. Never goes backwards; use it to measure durations.
            static Nanoseconds monotonic() noexcept;

            /// Wall-clock time since the Unix epoch (1970-01-01 UTC). Can jump if the system clock changes.
            static Nanoseconds realtime() noexcept;

            /// Blocks the calling thread for the full duration (retries when interrupted by signals).
            static void sleep_for(Nanoseconds duration) noexcept;
    };
}  // namespace mxpf