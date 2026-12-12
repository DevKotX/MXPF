// Copyright (c) 2026 DevKotX
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <MXPF/clock.hxx>
#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {

    struct ProcessOptions {
        /// Arguments, not including the program name.
        std::vector<std::string> args;
        std::optional<std::string> working_dir;
        /// Variables added to (or overriding) the inherited environment.
        std::vector<std::pair<std::string, std::string>> env;
        /// Start from an empty environment instead of inheriting ours.
        bool clear_env = false;
        /// Bytes written to the child's stdin (which is then closed).
        std::string input;
        /// Kill the child and fail with ErrorCode::Timeout if it runs longer.
        std::optional<Nanoseconds> timeout;
    };

    struct ProcessResult {
        int exit_code = -1;    // -1 if the process was killed by a signal
        int term_signal = 0;   // signal number that killed the process, 0 if it exited normally
        std::string output;        // captured stdout
        std::string error_output;  // captured stderr

        bool success() const noexcept { return term_signal == 0 && exit_code == 0; }
    };

    /// Available when MXPF_HAS_PROCESS is defined.
    class MXPF_API Process {
        public:
            Process() = delete;

            /// Runs a program to completion and captures stdout/stderr. `program` is looked up in PATH
            /// unless it contains a '/'. A program that cannot be started yields an error
            /// (e.g. NotFound, PermissionDenied); a program that runs and fails yields a normal result.
            static Result<ProcessResult> run(const std::string& program, const ProcessOptions& options = {});

            static std::uint64_t current_id() noexcept;
    };

}  // namespace mxpf