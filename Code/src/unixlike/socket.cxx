// Copyright (c) 2026 DevKotX
#include <MXPF/socket.hxx>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "internal.hxx"

namespace MXPF {
    namespace {

        using detail::last_error;
        using detail::UniqueFd;

        #if defined(MSG_NOSIGNAL)
            constexpr int kSendFlags = MSG_NOSIGNAL;
        #else
            constexpr int kSendFlags = 0;  // SO_NOSIGPIPE is set on the socket instead
        #endif

        class AddressList {
            private:
                addrinfo* head_ = nullptr;
            public:
                AddressList() = default;
                AddressList(const AddressList&) = delete;
                AddressList& operator=(const AddressList&) = delete;
                ~AddressList() {
                    if (head_ != nullptr) ::freeaddrinfo(head_);
                }

                Result<void> resolve(const char* host, std::uint16_t port, int family, int socktype, int flags) {
                    addrinfo hints{};
                    hints.ai_family = family;
                    hints.ai_socktype = socktype;
                    hints.ai_flags = flags;
                    const std::string service = std::to_string(port);
                    const int rc = ::getaddrinfo(host, service.c_str(), &hints, &head_);
                    if (rc == 0) return {};
                    head_ = nullptr;
                    if (rc == EAI_SYSTEM) return last_error();
                    ErrorCode code = ErrorCode::Unknown;
                    if (rc == EAI_NONAME) code = ErrorCode::NotFound;
                    if (rc == EAI_AGAIN) code = ErrorCode::Busy;
                    if (rc == EAI_MEMORY) code = ErrorCode::OutOfMemory;
                    return Error(code, ::gai_strerror(rc), rc);
                }

                // Entries in the order they should be tried; IPv6 first when `prefer_ipv6`.
                std::vector<const addrinfo*> entries(bool prefer_ipv6) const {
                    std::vector<const addrinfo*> list;
                    for (const addrinfo* p = head_; p != nullptr; p = p->ai_next) list.push_back(p);
                    if (prefer_ipv6) {
                    std::stable_partition(list.begin(), list.end(),
                                            [](const addrinfo* p) { return p->ai_family == AF_INET6; });
                    }
                    return list;
                }
        };

        Result<UniqueFd> make_socket(int family, int type, int protocol) {
            #if defined(SOCK_CLOEXEC)
            const int fd = ::socket(family, type | SOCK_CLOEXEC, protocol);
            #else
            const int fd = ::socket(family, type, protocol);
            #endif
            if (fd < 0) return last_error();
            UniqueFd owned(fd);
            #if !defined(SOCK_CLOEXEC)
            detail::set_cloexec(fd);
            #endif
            #if defined(SO_NOSIGPIPE)
            const int one = 1;
            ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
            #endif
            return owned;
        }

        Result<void> connect_with_timeout(int fd, const sockaddr* address, socklen_t length, std::optional<Nanoseconds> timeout) {
            Result<void> nonblocking = detail::set_nonblocking(fd, true);
            if (!nonblocking.ok()) return nonblocking;

            if (::connect(fd, address, length) != 0) {
                if (errno != EINPROGRESS && errno != EINTR) return last_error();
                Result<void> ready = detail::wait_fd(fd, POLLOUT, timeout);
                if (!ready.ok()) return ready;
                int so_error = 0;
                socklen_t so_length = sizeof so_error;
                if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_error, &so_length) != 0) return last_error();
                if (so_error != 0) return Error::from_native(so_error);
            }
            return detail::set_nonblocking(fd, false);
        }

        Result<void> bind_sockaddr(int fd, const addrinfo* entry) {
            const int one = 1;
            ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
            if (entry->ai_family == AF_INET6) {
                const int zero = 0;  // accept IPv4 clients too when binding "::"
                ::setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof zero);
            }
            if (::bind(fd, entry->ai_addr, entry->ai_addrlen) != 0) return last_error();
            return {};
        }

        std::uint16_t port_of(const sockaddr_storage& storage) {
            if (storage.ss_family == AF_INET) {
                return ntohs(reinterpret_cast<const sockaddr_in*>(&storage)->sin_port);
            }
            if (storage.ss_family == AF_INET6) {
                return ntohs(reinterpret_cast<const sockaddr_in6*>(&storage)->sin6_port);
            }
            return 0;
        }

        std::string address_of(const sockaddr_storage& storage) {
            char text[INET6_ADDRSTRLEN] = {};
            if (storage.ss_family == AF_INET) {
                ::inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in*>(&storage)->sin_addr, text, sizeof text);
            } else if (storage.ss_family == AF_INET6) {
                ::inet_ntop(AF_INET6, &reinterpret_cast<const sockaddr_in6*>(&storage)->sin6_addr, text, sizeof text);
            }
            return text;
        }

        }  // namespace

    Socket::Socket(Socket&& other) noexcept : handle_(other.handle_), open_(other.open_) {
        other.open_ = false;
    }

    Socket& Socket::operator=(Socket&& other) noexcept {
        if (this != &other) {
            close();
            handle_ = other.handle_;
            open_ = other.open_;
            other.open_ = false;
        }
        return *this;
    }

    Socket::~Socket() { close(); }

    Result<Socket> Socket::connect_tcp(const std::string& host, std::uint16_t port, std::optional<Nanoseconds> timeout) {
        AddressList addresses;
        Result<void> resolved = addresses.resolve(host.c_str(), port, AF_UNSPEC, SOCK_STREAM, 0);
        if (!resolved.ok()) return resolved.error();

        Error last(ErrorCode::NotFound, "no usable address for " + host);
        for (const addrinfo* entry : addresses.entries(false)) {
            Result<UniqueFd> created = make_socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
            if (!created.ok()) {
            last = created.error();
            continue;
            }
            UniqueFd fd = std::move(created).value();
            Result<void> connected = connect_with_timeout(fd.get(), entry->ai_addr, entry->ai_addrlen, timeout);
            if (!connected.ok()) {
            last = connected.error();
            continue;
            }
            return adopt(fd.release());
        }
        return last;
    }

    Result<Socket> Socket::listen_tcp(const std::string& address, std::uint16_t port, int backlog) {
        AddressList addresses;
        Result<void> resolved = addresses.resolve(address.empty() ? nullptr : address.c_str(), port, AF_UNSPEC, SOCK_STREAM, AI_PASSIVE);
        if (!resolved.ok()) return resolved.error();

        Error last(ErrorCode::NotFound, "no usable address to listen on");
        for (const addrinfo* entry : addresses.entries(address.empty())) {
            Result<UniqueFd> created = make_socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
            if (!created.ok()) {
            last = created.error();
            continue;
            }
            UniqueFd fd = std::move(created).value();
            Result<void> bound = bind_sockaddr(fd.get(), entry);
            if (!bound.ok()) {
            last = bound.error();
            continue;
            }
            if (::listen(fd.get(), backlog) != 0) {
            last = last_error();
            continue;
            }
            return adopt(fd.release());
        }
        return last;
    }

    Result<Socket> Socket::bind_udp(const std::string& address, std::uint16_t port) {
        AddressList addresses;
        Result<void> resolved = addresses.resolve(address.empty() ? nullptr : address.c_str(), port, AF_UNSPEC,
                                                    SOCK_DGRAM, AI_PASSIVE);
        if (!resolved.ok()) return resolved.error();

        Error last(ErrorCode::NotFound, "no usable address to bind");
        for (const addrinfo* entry : addresses.entries(address.empty())) {
            Result<UniqueFd> created = make_socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
            if (!created.ok()) {
            last = created.error();
            continue;
            }
            UniqueFd fd = std::move(created).value();
            Result<void> bound = bind_sockaddr(fd.get(), entry);
            if (!bound.ok()) {
            last = bound.error();
            continue;
            }
            return adopt(fd.release());
        }
        return last;
    }

    Result<std::uint16_t> Socket::local_port() const {
        sockaddr_storage storage{};
        socklen_t length = sizeof storage;
        if (::getsockname(handle_, reinterpret_cast<sockaddr*>(&storage), &length) != 0) return last_error();
        return port_of(storage);
    }

    Result<Socket> Socket::accept(std::optional<Nanoseconds> timeout) {
        if (timeout) {
            Result<void> ready = detail::wait_fd(handle_, POLLIN, timeout);
            if (!ready.ok()) return ready.error();
        }
        for (;;) {
            const int fd = ::accept(handle_, nullptr, nullptr);
            if (fd >= 0) {
            UniqueFd owned(fd);
            detail::set_cloexec(fd);
        #if defined(SO_NOSIGPIPE)
            const int one = 1;
            ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
        #endif
            return adopt(owned.release());
            }
            if (errno != EINTR) return last_error();
        }
    }

    Result<std::size_t> Socket::receive(void* buffer, std::size_t size, std::optional<Nanoseconds> timeout) {
        if (timeout) {
            Result<void> ready = detail::wait_fd(handle_, POLLIN, timeout);
            if (!ready.ok()) return ready.error();
        }
        for (;;) {
            const ssize_t n = ::recv(handle_, buffer, size, 0);
            if (n >= 0) return static_cast<std::size_t>(n);
            if (errno != EINTR) return last_error();
        }
    }

    Result<void> Socket::send_all(const void* data, std::size_t size) {
        const char* p = static_cast<const char*>(data);
        std::size_t done = 0;
        while (done < size) {
            const ssize_t n = ::send(handle_, p + done, size - done, kSendFlags);
            if (n < 0) {
            if (errno == EINTR) continue;
            return last_error();
            }
            done += static_cast<std::size_t>(n);
        }
        return {};
    }

    Result<void> Socket::shutdown_write() {
        if (::shutdown(handle_, SHUT_WR) != 0) return last_error();
        return {};
    }

    Result<std::size_t> Socket::send_to(const std::string& host, std::uint16_t port, const void* data, std::size_t size) {
        sockaddr_storage local{};
        socklen_t local_length = sizeof local;
        if (::getsockname(handle_, reinterpret_cast<sockaddr*>(&local), &local_length) != 0) return last_error();

        // Resolve in the socket's own family; v4-mapped addresses let an IPv6 socket reach IPv4 hosts.
        AddressList addresses;
        Result<void> resolved = addresses.resolve(host.c_str(), port, local.ss_family, SOCK_DGRAM, AI_V4MAPPED);
        if (!resolved.ok()) return resolved.error();
        const std::vector<const addrinfo*> entries = addresses.entries(false);
        if (entries.empty()) return Error(ErrorCode::NotFound, "no usable address for " + host);

        for (;;) {
            const ssize_t n = ::sendto(handle_, data, size, kSendFlags, entries.front()->ai_addr,
                                    entries.front()->ai_addrlen);
            if (n >= 0) return static_cast<std::size_t>(n);
            if (errno != EINTR) return last_error();
        }
    }

    Result<Datagram> Socket::receive_from(void* buffer, std::size_t size, std::optional<Nanoseconds> timeout) {
        if (timeout) {
            Result<void> ready = detail::wait_fd(handle_, POLLIN, timeout);
            if (!ready.ok()) return ready.error();
        }
        for (;;) {
            sockaddr_storage from{};
            socklen_t from_length = sizeof from;
            const ssize_t n = ::recvfrom(handle_, buffer, size, 0, reinterpret_cast<sockaddr*>(&from), &from_length);
            if (n >= 0) {
            Datagram datagram;
            datagram.size = static_cast<std::size_t>(n);
            datagram.address = address_of(from);
            datagram.port = port_of(from);
            return datagram;
            }
            if (errno != EINTR) return last_error();
        }
    }

    Result<void> Socket::close() {
        if (!open_) return {};
        open_ = false;
        if (::close(handle_) != 0 && errno != EINTR) return last_error();
        return {};
    }

    Socket Socket::adopt(NativeSocketHandle handle) noexcept {
        Socket socket;
        socket.handle_ = handle;
        socket.open_ = true;
        return socket;
    }

}  // namespace mxpf