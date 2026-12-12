// Copyright (c) 2026 DevKotX
#pragma once

#include <cassert>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include <MXPF/export.hxx>

namespace MXPF {

    /// Portable error categories. The raw OS code is kept in Error::native_code().
    enum class ErrorCode : int {
        Unknown = 0,
        InvalidArgument,
        NotFound,
        AlreadyExists,
        PermissionDenied,
        OutOfMemory,
        Busy,
        WouldBlock,
        Timeout,
        Interrupted,
        Unsupported,
        IoError,
        AddressInUse,
        ConnectionRefused,
        ConnectionReset,
        BrokenPipe,
        NoSpace,
        IsADirectory,
        NotADirectory,
        TooManyOpenFiles,
    };

    constexpr const char* to_string(ErrorCode code) noexcept {
        switch (code) {
            case ErrorCode::Unknown:          return "Unknown";
            case ErrorCode::InvalidArgument:  return "InvalidArgument";
            case ErrorCode::NotFound:         return "NotFound";
            case ErrorCode::AlreadyExists:    return "AlreadyExists";
            case ErrorCode::PermissionDenied: return "PermissionDenied";
            case ErrorCode::OutOfMemory:      return "OutOfMemory";
            case ErrorCode::Busy:             return "Busy";
            case ErrorCode::WouldBlock:       return "WouldBlock";
            case ErrorCode::Timeout:          return "Timeout";
            case ErrorCode::Interrupted:      return "Interrupted";
            case ErrorCode::Unsupported:      return "Unsupported";
            case ErrorCode::IoError:          return "IoError";
            case ErrorCode::AddressInUse:     return "AddressInUse";
            case ErrorCode::ConnectionRefused: return "ConnectionRefused";
            case ErrorCode::ConnectionReset:  return "ConnectionReset";
            case ErrorCode::BrokenPipe:       return "BrokenPipe";
            case ErrorCode::NoSpace:          return "NoSpace";
            case ErrorCode::IsADirectory:     return "IsADirectory";
            case ErrorCode::NotADirectory:    return "NotADirectory";
            case ErrorCode::TooManyOpenFiles: return "TooManyOpenFiles";
        }
        return "Unknown";
    }

    class MXPF_API Error {
        private:
            ErrorCode code_;
            int native_code_;
            std::string message_;
        public:
            Error(ErrorCode code, std::string message = {}, int native_code = 0)
                : code_(code), native_code_(native_code), message_(std::move(message)) {}

            /// Builds an Error from the platform's native error number
            /// (errno on UnixLike, GetLastError() on Windows).
            static Error from_native(int native_code);

            ErrorCode code() const noexcept { return code_; }
            int native_code() const noexcept { return native_code_; }
            const std::string& message() const noexcept { return message_; }

            /// "NotFound: No such file or directory (native 2)"
            std::string describe() const {
                std::string out = to_string(code_);
                if (!message_.empty()) out += ": " + message_;
                if (native_code_ != 0) out += " (native " + std::to_string(native_code_) + ")";
                return out;
            }
    };

    /// Either a value of type T or an Error. No exceptions are used.
    /// Calling value() on an error (or error() on a value) is a programming bug.
    template <class T>
    class Result {
        private:
            std::variant<T, Error> data_;
        public:
            Result(T value) : data_(std::in_place_index<0>, std::move(value)) {}
            Result(Error error) : data_(std::in_place_index<1>, std::move(error)) {}

            bool ok() const noexcept { return data_.index() == 0; }
            explicit operator bool() const noexcept { return ok(); }

            T& value() & { assert(ok()); return *std::get_if<0>(&data_); }
            const T& value() const& { assert(ok()); return *std::get_if<0>(&data_); }
            T&& value() && { assert(ok()); return std::move(*std::get_if<0>(&data_)); }

            const Error& error() const { assert(!ok()); return *std::get_if<1>(&data_); }

            template <class U>
            T value_or(U&& fallback) const& {
                return ok() ? *std::get_if<0>(&data_) : static_cast<T>(std::forward<U>(fallback));
            }
    };

    template <>
    class Result<void> {
        private:
            std::optional<Error> error_;
        public:
            Result() = default;
            Result(Error error) : error_(std::move(error)) {}

            bool ok() const noexcept { return !error_.has_value(); }
            explicit operator bool() const noexcept { return ok(); }

            const Error& error() const { assert(!ok()); return *error_; }
    };
}  // namespace mxpf