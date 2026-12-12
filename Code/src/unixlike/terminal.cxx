// Copyright (c) 2026 DevKotX
#include <MXPF/terminal.hxx>

#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <string>
#include <utility>

#include <MXPF/system.hxx>

#include "internal.hxx"

namespace MXPF {
    namespace {

        int fd_of(Terminal::Stream stream) noexcept {
        switch (stream) {
            case Terminal::Stream::Input:  return STDIN_FILENO;
            case Terminal::Stream::Output: return STDOUT_FILENO;
            case Terminal::Stream::Error:  return STDERR_FILENO;
        }
        return STDOUT_FILENO;
        }

    }  // namespace

    bool Terminal::is_terminal(Stream stream) noexcept { return ::isatty(fd_of(stream)) == 1; }

    Result<TerminalSize> Terminal::size(Stream stream) {
        winsize ws{};
        if (::ioctl(fd_of(stream), TIOCGWINSZ, &ws) != 0) return detail::last_error();
        if (ws.ws_col == 0 || ws.ws_row == 0) {
            return Error(ErrorCode::Unsupported, "terminal size is not known");
        }
        TerminalSize size;
        size.columns = ws.ws_col;
        size.rows = ws.ws_row;
        return size;
    }

    bool Terminal::supports_color(Stream stream) {
        if (auto no_color = System::env("NO_COLOR"); no_color && !no_color->empty()) return false;
        if (auto force = System::env("FORCE_COLOR"); force && !force->empty() && *force != "0") return true;
        if (!is_terminal(stream)) return false;
        auto term = System::env("TERM");
        return !(term && *term == "dumb");
    }

    struct RawMode::State {
        int fd = -1;
        termios original{};
        bool active = false;
    };

    RawMode::RawMode(std::unique_ptr<State> state) noexcept : state_(std::move(state)) {}
    RawMode::RawMode(RawMode&& other) noexcept = default;
    RawMode& RawMode::operator=(RawMode&& other) noexcept {
        if (this != &other) {
            restore();
            state_ = std::move(other.state_);
        }
        return *this;
    }
    RawMode::~RawMode() { restore(); }

    Result<RawMode> RawMode::enable(Terminal::Stream stream) {
        const int fd = fd_of(stream);
        termios original{};
        if (::tcgetattr(fd, &original) != 0) return detail::last_error();

        termios raw = original;
        raw.c_iflag &= ~static_cast<tcflag_t>(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
        raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | IEXTEN | ISIG);
        raw.c_cc[VMIN] = 1;   // return as soon as one byte is available
        raw.c_cc[VTIME] = 0;
        if (::tcsetattr(fd, TCSAFLUSH, &raw) != 0) return detail::last_error();

        auto state = std::make_unique<State>();
        state->fd = fd;
        state->original = original;
        state->active = true;
        return RawMode(std::move(state));
    }

    Result<void> RawMode::restore() {
        if (!state_ || !state_->active) return {};
        state_->active = false;
        if (::tcsetattr(state_->fd, TCSAFLUSH, &state_->original) != 0) return detail::last_error();
        return {};
    }

}  // namespace mxpf