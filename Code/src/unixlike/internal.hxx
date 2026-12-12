// Copyright (c) 2026 DevKotX
#pragma once

#include <cerrno>

#include <MXPF/error.hxx>

namespace MXPF::detail {
    /// Error built from the current errno.
    inline Error last_error() { return Error::from_native(errno); }
}  // namespace MXPF::detail