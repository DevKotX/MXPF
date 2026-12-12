
// Copyright (c) 2026 DevKotX
#include <MXPF/system.hxx>

#include <pwd.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <cstdlib>
#include <vector>

#if defined(__linux__)
    #include <sched.h>
#endif

#include "internal.hxx"

namespace MXPF {

    Result<OsInfo> System::os_info() {
        utsname u{};
        if (uname(&u) != 0) return detail::last_error();
        return OsInfo{u.sysname, u.release, u.version, u.machine};
    }

    unsigned System::cpu_count() noexcept {
        #if defined(__linux__) && defined(CPU_COUNT)
            cpu_set_t set;
            CPU_ZERO(&set);
            if (sched_getaffinity(0, sizeof(set), &set) == 0) {
                const int n = CPU_COUNT(&set);
                if (n > 0) return static_cast<unsigned>(n);
            }
        #endif
        const long n = sysconf(_SC_NPROCESSORS_ONLN);
        return n > 0 ? static_cast<unsigned>(n) : 1u;
    }

    Result<std::uint64_t> System::total_memory() {
        #if defined(_SC_PHYS_PAGES) && defined(_SC_PAGESIZE)
            const long pages = sysconf(_SC_PHYS_PAGES);
            const long page_size = sysconf(_SC_PAGESIZE);
            if (pages > 0 && page_size > 0) {
                return static_cast<std::uint64_t>(pages) * static_cast<std::uint64_t>(page_size);
            }
        #endif
        return Error(ErrorCode::Unsupported, "total memory is not available on this system");
    }

    Result<std::string> System::hostname() {
        char buf[256];
        if (gethostname(buf, sizeof buf) != 0) return detail::last_error();
        buf[sizeof buf - 1] = '\0';
        return std::string(buf);
    }

    std::optional<std::string> System::env(const std::string& name) {
        const char* value = std::getenv(name.c_str());
        if (value == nullptr) return std::nullopt;
        return std::string(value);
    }

    Result<std::string> System::home_dir() {
        if (auto home = env("HOME"); home && !home->empty()) return *home;

        const long hint = sysconf(_SC_GETPW_R_SIZE_MAX);
        std::vector<char> buffer(hint > 0 ? static_cast<std::size_t>(hint) : 16384);

        passwd entry{};
        passwd* found = nullptr;
        const int rc = getpwuid_r(getuid(), &entry, buffer.data(), buffer.size(), &found);
        if (rc != 0) return Error::from_native(rc);
        if (found == nullptr || found->pw_dir == nullptr || *found->pw_dir == '\0') {
            return Error(ErrorCode::NotFound, "home directory not found");
        }
        return std::string(found->pw_dir);
    }

    std::string System::temp_dir() {
        if (auto tmp = env("TMPDIR"); tmp && !tmp->empty()) return *tmp;
        return "/tmp";
    }
}  // namespace mxpf