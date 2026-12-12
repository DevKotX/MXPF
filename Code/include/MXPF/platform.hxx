// Copyright (c) 2026 DevKotX
#pragma once

// The build normally defines MXPF_PLATFORM_<NAME>=1 (see CMakeLists.txt).
// This fallback keeps the headers usable from other build systems.
#if !defined(MXPF_PLATFORM_WINDOWS) && !defined(MXPF_PLATFORM_ANDROID) && \
    !defined(MXPF_PLATFORM_DARWIN) && !defined(MXPF_PLATFORM_UNIX) &&    \
    !defined(MXPF_PLATFORM_WEB)
  #if defined(__EMSCRIPTEN__)
    #define MXPF_PLATFORM_WEB 1
  #elif defined(__ANDROID__)
    #define MXPF_PLATFORM_ANDROID 1
  #elif defined(__APPLE__)
    #define MXPF_PLATFORM_DARWIN 1
  #elif defined(_WIN32)
    #define MXPF_PLATFORM_WINDOWS 1
  #elif defined(__unix__) || defined(__unix)
    #define MXPF_PLATFORM_UNIX 1
  #else
    #error "MXPF: unsupported platform"
  #endif
#endif

// Architecture
#if defined(__x86_64__) || defined(_M_X64)
  #define MXPF_ARCH_X86_64 1
#elif defined(__i386__) || defined(_M_IX86)
  #define MXPF_ARCH_X86 1
#elif defined(__aarch64__) || defined(_M_ARM64)
  #define MXPF_ARCH_ARM64 1
#elif defined(__arm__) || defined(_M_ARM)
  #define MXPF_ARCH_ARM 1
#elif defined(__wasm__)
  #define MXPF_ARCH_WASM 1
#else
  #define MXPF_ARCH_UNKNOWN 1
#endif

// Compiler (clang defines __GNUC__ too, so test it first)
#if defined(__clang__)
  #define MXPF_COMPILER_CLANG 1
#elif defined(__GNUC__)
  #define MXPF_COMPILER_GCC 1
#elif defined(_MSC_VER)
  #define MXPF_COMPILER_MSVC 1
#endif

// Capability macros. Headers always declare the full API; where a capability is
// missing the functions return ErrorCode::Unsupported (or are not implemented
// at all on that platform), so check these macros before relying on them.
#if !defined(MXPF_PLATFORM_WEB)
  #define MXPF_HAS_PROCESS 1
  #define MXPF_HAS_SHARED_LIBRARY 1
  #define MXPF_HAS_SOCKET 1
  #define MXPF_HAS_MMAP 1
#endif

namespace MXPF {

    /// Name of the platform this build targets: "windows", "android", "darwin", "unix" or "web".
    inline constexpr const char* platform_name() noexcept {
    #if defined(MXPF_PLATFORM_WEB)
      return "web";
    #elif defined(MXPF_PLATFORM_ANDROID)
      return "android";
    #elif defined(MXPF_PLATFORM_DARWIN)
      return "darwin";
    #elif defined(MXPF_PLATFORM_WINDOWS)
      return "windows";
    #else
      return "unix";
    #endif
    }
}  // namespace mxpf
