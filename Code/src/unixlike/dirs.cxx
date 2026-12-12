// Copyright (c) 2026 DevKotX
#include <MXPF/dirs.hxx>

#include <MXPF/system.hxx>

namespace mxpf {
    namespace {

        // $<xdg_var> if it is an absolute path (the spec says to ignore relative ones),
        // otherwise $HOME/<home_suffix>.
        Result<std::string> xdg_base(const char* xdg_var, const char* home_suffix) {
            if (auto value = System::env(xdg_var); value && !value->empty() && value->front() == '/') {
                return *value;
            }
            Result<std::string> home = System::home_dir();
            if (!home.ok()) return home.error();
            return home.value() + "/" + home_suffix;
        }

        Result<std::string> app_dir(const char* xdg_var, const char* home_suffix, const std::string& app_name) {
            if (app_name.empty() || app_name.find('/') != std::string::npos) {
                return Error(ErrorCode::InvalidArgument, "app name must be non-empty and contain no '/'");
            }
            Result<std::string> base = xdg_base(xdg_var, home_suffix);
            if (!base.ok()) return base.error();
            return base.value() + "/" + app_name;
        }

    }  // namespace

    Result<std::string> Dirs::config_dir(const std::string& app_name) {
        return app_dir("XDG_CONFIG_HOME", ".config", app_name);
    }

    Result<std::string> Dirs::data_dir(const std::string& app_name) {
        return app_dir("XDG_DATA_HOME", ".local/share", app_name);
    }

    Result<std::string> Dirs::cache_dir(const std::string& app_name) {
        return app_dir("XDG_CACHE_HOME", ".cache", app_name);
    }

    Result<std::string> Dirs::state_dir(const std::string& app_name) {
        return app_dir("XDG_STATE_HOME", ".local/state", app_name);
    }

}  // namespace mxpf