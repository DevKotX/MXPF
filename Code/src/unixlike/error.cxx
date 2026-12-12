// Copyright (c) 2026 DevKotX
#include <MXPF/error.hxx>

#include <cerrno>
#include <system_error>

namespace MXPF {
    namespace {

        struct Mapping {
            int native;
            ErrorCode code;
        };

        // A table (not a switch) because some errno values alias each other
        // (EAGAIN/EWOULDBLOCK, ENOTSUP/EOPNOTSUPP) on some systems. First match wins.
        constexpr Mapping kMappings[] = {
            {ENOENT, ErrorCode::NotFound},
            {EEXIST, ErrorCode::AlreadyExists},
            {EACCES, ErrorCode::PermissionDenied},
            {EPERM, ErrorCode::PermissionDenied},
            {EINVAL, ErrorCode::InvalidArgument},
            {ENOMEM, ErrorCode::OutOfMemory},
            {EBUSY, ErrorCode::Busy},
            {EAGAIN, ErrorCode::WouldBlock},
            {EWOULDBLOCK, ErrorCode::WouldBlock},
            {ETIMEDOUT, ErrorCode::Timeout},
            {EINTR, ErrorCode::Interrupted},
            {ENOSYS, ErrorCode::Unsupported},
            {ENOTSUP, ErrorCode::Unsupported},
            {EOPNOTSUPP, ErrorCode::Unsupported},
            {EIO, ErrorCode::IoError},
            {ENOTTY, ErrorCode::Unsupported},
            {EADDRINUSE, ErrorCode::AddressInUse},
            {ECONNREFUSED, ErrorCode::ConnectionRefused},
            {ECONNRESET, ErrorCode::ConnectionReset},
            {ECONNABORTED, ErrorCode::ConnectionReset},
            {EPIPE, ErrorCode::BrokenPipe},
            {ENOSPC, ErrorCode::NoSpace},
            {EISDIR, ErrorCode::IsADirectory},
            {ENOTDIR, ErrorCode::NotADirectory},
            {EMFILE, ErrorCode::TooManyOpenFiles},
            {ENFILE, ErrorCode::TooManyOpenFiles},
        };

    }  // namespace

    Error Error::from_native(int native_code) {
        ErrorCode code = ErrorCode::Unknown;
        for (const Mapping& m : kMappings) {
            if (m.native == native_code) {
            code = m.code;
            break;
            }
        }
        return Error(code, std::system_category().message(native_code), native_code);
    }

}  // namespace mxpf