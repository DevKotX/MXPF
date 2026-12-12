// Copyright (c) 2026 DevKotX
#include <MXPF/sharedlibrary.hxx>

#include <dlfcn.h>
#include <unistd.h>

#include <utility>

#include "internal.hxx"

namespace MXPF {
    namespace {

        std::string take_dl_error() {
            const char* message = ::dlerror();
            return message != nullptr ? message : "unknown dynamic loader error";
        }

    }  // namespace

    SharedLibrary::SharedLibrary(SharedLibrary&& other) noexcept : handle_(other.handle_) {
        other.handle_ = nullptr;
    }

    SharedLibrary& SharedLibrary::operator=(SharedLibrary&& other) noexcept {
        if (this != &other) {
            close();
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }

    SharedLibrary::~SharedLibrary() { close(); }

    Result<SharedLibrary> SharedLibrary::open(const std::string& path) {
        if (path.empty()) return Error(ErrorCode::InvalidArgument, "empty library path");

        ::dlerror();  // clear any stale error
        void* handle = ::dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (handle == nullptr) {
            std::string message = take_dl_error();
            const bool missing =
                (path.find('/') != std::string::npos && ::access(path.c_str(), F_OK) != 0) ||
                message.find("No such file") != std::string::npos ||
                message.find("not found") != std::string::npos;
            return Error(missing ? ErrorCode::NotFound : ErrorCode::Unknown, std::move(message));
        }

        SharedLibrary library;
        library.handle_ = handle;
        return library;
    }

    std::string SharedLibrary::file_name(const std::string& base_name) { return "lib" + base_name + ".so"; }

    Result<void*> SharedLibrary::symbol(const std::string& name) const {
        if (handle_ == nullptr) return Error(ErrorCode::InvalidArgument, "library is not open");
        ::dlerror();
        void* address = ::dlsym(handle_, name.c_str());
        if (address == nullptr) {
            // A symbol may legitimately be null; only dlerror() tells a failure apart.
            if (const char* message = ::dlerror(); message != nullptr) {
            return Error(ErrorCode::NotFound, message);
            }
        }
        return address;
    }

    Result<void> SharedLibrary::close() {
        if (handle_ == nullptr) return {};
        void* handle = handle_;
        handle_ = nullptr;
        if (::dlclose(handle) != 0) return Error(ErrorCode::Unknown, take_dl_error());
        return {};
    }

}  // namespace mxpf