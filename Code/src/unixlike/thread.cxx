// Copyright (c) 2026 DevKotX
#include <MXPF/thread.hxx>

#include <pthread.h>
#include <unistd.h>

#if defined(__linux__)
  #include <sched.h>
  #include <sys/syscall.h>
#elif defined(__FreeBSD__) || defined(__OpenBSD__)
  #include <pthread_np.h>
#endif

#include "internal.hxx"

namespace MXPF {

    std::uint64_t Thread::current_id() noexcept {
        #if defined(__linux__)
            return static_cast<std::uint64_t>(::syscall(SYS_gettid));
        #else
            return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(::pthread_self()));
        #endif
    }

    Result<void> Thread::set_current_name(const std::string& name) {
        #if defined(__linux__)
            // The kernel limit is 15 characters plus the terminator.
            const std::string shortened = name.substr(0, 15);
            const int rc = ::pthread_setname_np(::pthread_self(), shortened.c_str());
            if (rc != 0) return Error::from_native(rc);
            return {};
        #elif defined(__FreeBSD__) || defined(__OpenBSD__)
            ::pthread_set_name_np(::pthread_self(), name.c_str());
            return {};
        #else
            (void)name;
            return Error(ErrorCode::Unsupported, "naming threads is not supported on this system");
        #endif
    }

    Result<std::string> Thread::current_name() {
        #if defined(__linux__)
        char buffer[32] = {};
        const int rc = ::pthread_getname_np(::pthread_self(), buffer, sizeof buffer);
        if (rc != 0) return Error::from_native(rc);
        return std::string(buffer);
        #else
        return Error(ErrorCode::Unsupported, "reading thread names is not supported on this system");
        #endif
    }

    Result<void> Thread::set_current_affinity(const std::vector<unsigned>& cpus) {
        if (cpus.empty()) return Error(ErrorCode::InvalidArgument, "empty CPU list");
        #if defined(__linux__) && defined(CPU_SETSIZE)
            cpu_set_t set;
            CPU_ZERO(&set);
            for (const unsigned cpu : cpus) {
                if (cpu >= CPU_SETSIZE) return Error(ErrorCode::InvalidArgument, "CPU index out of range");
                CPU_SET(cpu, &set);
            }
            // pid 0 = the calling thread on Linux.
            if (::sched_setaffinity(0, sizeof set, &set) != 0) return detail::last_error();
            return {};
        #else
            return Error(ErrorCode::Unsupported, "thread affinity is not supported on this system");
        #endif
    }

}  // namespace mxpf