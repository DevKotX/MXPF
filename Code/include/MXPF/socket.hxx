// Copyright (c) 2026 DevKotX
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <MXPF/clock.hxx>
#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {

    #if defined(MXPF_PLATFORM_WINDOWS)
        using NativeSocketHandle = std::uintptr_t;
    #else
        using NativeSocketHandle = int;
    #endif

    struct Datagram {
        std::size_t size = 0;  // bytes received
        std::string address;   // sender address (numeric)
        std::uint16_t port = 0;
    };

    /// A TCP or UDP socket (IPv4 and IPv6). Move-only; blocking, with optional timeouts.
    /// Host-name resolution (getaddrinfo) is blocking and is not covered by the timeouts.
    /// Available when MXPF_HAS_SOCKET is defined.
    class MXPF_API Socket {
        private:
            static Socket adopt(NativeSocketHandle handle) noexcept;

            NativeSocketHandle handle_{};
            bool open_ = false;
        public:
            Socket() noexcept = default;
            Socket(Socket&& other) noexcept;
            Socket& operator=(Socket&& other) noexcept;
            Socket(const Socket&) = delete;
            Socket& operator=(const Socket&) = delete;
            ~Socket();

            /// Connects to host:port. The timeout applies to each resolved address.
            static Result<Socket> connect_tcp(const std::string& host, std::uint16_t port, std::optional<Nanoseconds> timeout = std::nullopt);

            /// Listens on `address` (empty = all interfaces, dual-stack when possible). Port 0 picks a free port.
            static Result<Socket> listen_tcp(const std::string& address, std::uint16_t port, int backlog = 128);

            /// Binds a UDP socket. Port 0 picks a free port.
            static Result<Socket> bind_udp(const std::string& address, std::uint16_t port);

            bool is_open() const noexcept { return open_; }
            NativeSocketHandle native_handle() const noexcept { return handle_; }

            /// Port this socket is bound to.
            Result<std::uint16_t> local_port() const;

            // --- TCP ---
            Result<Socket> accept(std::optional<Nanoseconds> timeout = std::nullopt);
            /// Returns the bytes received; 0 means the peer closed the connection.
            /// Fails with ErrorCode::Timeout when the timeout expires first.
            Result<std::size_t> receive(void* buffer, std::size_t size, std::optional<Nanoseconds> timeout = std::nullopt);
            /// Sends everything (retries partial sends). A closed peer yields ErrorCode::BrokenPipe/ConnectionReset,
            /// never a SIGPIPE signal.
            Result<void> send_all(const void* data, std::size_t size);
            /// Signals "no more data from me" while still allowing receive().
            Result<void> shutdown_write();

            // --- UDP ---
            Result<std::size_t> send_to(const std::string& host, std::uint16_t port, const void* data, std::size_t size);
            Result<Datagram> receive_from(void* buffer, std::size_t size, std::optional<Nanoseconds> timeout = std::nullopt);

            Result<void> close();
    };

}  // namespace mxpf