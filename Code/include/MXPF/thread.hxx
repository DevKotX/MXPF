#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {

    /// Operations on the calling thread that std::thread does not offer.
    /// Use std::thread / std::mutex for creating threads and synchronisation.
    class MXPF_API Thread {
        public:
            Thread() = delete;

            /// Operating-system thread id (as shown by debuggers and tools such as top -H).
            static std::uint64_t current_id() noexcept;

            /// Names the calling thread (visible in debuggers/profilers). Long names are truncated
            /// to what the OS allows (15 characters on Linux). Unsupported where the OS has no API.
            static Result<void> set_current_name(const std::string& name);
            static Result<std::string> current_name();

            /// Restricts the calling thread to the given CPUs. Unsupported where the OS has no API.
            static Result<void> set_current_affinity(const std::vector<unsigned>& cpus);
    };

}  // namespace mxpf