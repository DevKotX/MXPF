// Copyright (c) 2026 DevKotX
#pragma once

#include <string>

#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {

    /// A dynamically loaded library (dlopen/LoadLibrary). Move-only.
    /// Available when MXPF_HAS_SHARED_LIBRARY is defined.
    class MXPF_API SharedLibrary {
        private:
            void* handle_ = nullptr;
        public:
            SharedLibrary() noexcept = default;
            SharedLibrary(SharedLibrary&& other) noexcept;
            SharedLibrary& operator=(SharedLibrary&& other) noexcept;
            SharedLibrary(const SharedLibrary&) = delete;
            SharedLibrary& operator=(const SharedLibrary&) = delete;
            ~SharedLibrary();

            /// Loads a library. A name without '/' is searched by the system loader.
            static Result<SharedLibrary> open(const std::string& path);

            /// Platform file name for a library base name: "foo" -> "libfoo.so" (UnixLike).
            static std::string file_name(const std::string& base_name);

            bool is_open() const noexcept { return handle_ != nullptr; }

            Result<void*> symbol(const std::string& name) const;

            /// Looks up a function and casts it to `Fn` (a function pointer type). The caller is
            /// responsible for the type matching the real signature.
            template <class Fn>
            Result<Fn> function(const std::string& name) const {
                Result<void*> sym = symbol(name);
                if (!sym.ok()) return sym.error();
                return reinterpret_cast<Fn>(sym.value());
            }

            Result<void> close();
    };

}  // namespace mxpf