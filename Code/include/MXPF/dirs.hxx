// Copyright (c) 2026 DevKotX
#pragma once

#include <string>

#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {

    /// Per-user application directories. The directory is NOT created; only its path is computed.
    /// UnixLike follows the XDG Base Directory spec ($XDG_*_HOME, then ~/.config, ~/.local/share, ...).
    class MXPF_API Dirs {
        public:
            Dirs() = delete;

            static Result<std::string> config_dir(const std::string& app_name);
            static Result<std::string> data_dir(const std::string& app_name);
            static Result<std::string> cache_dir(const std::string& app_name);
            static Result<std::string> state_dir(const std::string& app_name);
    };

}  // namespace mxpf