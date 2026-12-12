// Copyright (c) 2026 DevKotX
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {

    struct OsInfo {
        std::string name;     // e.g. "Linux"
        std::string release;  // e.g. "6.8.0"
        std::string version;
        std::string machine;  // e.g. "x86_64"
    };

    class MXPF_API System {
        public:
            System() = delete;

            static Result<OsInfo> os_info();

            /// Logical CPUs available to this process (honours affinity / cpusets on Linux). Always >= 1.
            static unsigned cpu_count() noexcept;

            /// Physical memory in bytes.
            static Result<std::uint64_t> total_memory();

            static Result<std::string> hostname();

            /// Value of an environment variable; an empty value is still a value.
            static std::optional<std::string> env(const std::string& name);

            /// $HOME, falling back to the password database.
            static Result<std::string> home_dir();

            /// $TMPDIR, falling back to "/tmp".
            static std::string temp_dir();
    };
}  // namespace MXPF