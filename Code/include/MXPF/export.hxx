// Copyright (c) 2026 DevKotX
#pragma once

#include <MXPF/platform.hxx>

// MXPF_API marks the public symbols of the shared library.
#if defined(MXPF_PLATFORM_WINDOWS)
  #if defined(MXPF_BUILDING_SHARED)
    #define MXPF_API __declspec(dllexport)
  #elif defined(MXPF_USING_SHARED)
    #define MXPF_API __declspec(dllimport)
  #else
    #define MXPF_API
  #endif
#elif defined(__GNUC__) || defined(__clang__)
  #define MXPF_API __attribute__((visibility("default")))
#else
  #define MXPF_API
#endif