// Copyright (c) 2026 DevKotX
#pragma once

#include <memory>

#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {

    struct TerminalSize {
        unsigned columns = 0;
        unsigned rows = 0;
    };

    class MXPF_API Terminal {
        public:
            enum class Stream { Input, Output, Error };

            Terminal() = delete;

            /// True if the stream is attached to an interactive terminal (not a pipe or file).
            static bool is_terminal(Stream stream = Stream::Output) noexcept;

            /// Size of the terminal. Fails (Unsupported) when the stream is not a terminal.
            static Result<TerminalSize> size(Stream stream = Stream::Output);

            /// Whether coloured output is appropriate: honours NO_COLOR, FORCE_COLOR and TERM=dumb.
            static bool supports_color(Stream stream = Stream::Output);
    };

    /// While alive, the terminal delivers input immediately and unechoed (no line buffering,
    /// no Ctrl-C signal). Output processing is unchanged. The previous mode is restored
    /// on destruction. Move-only.
    class MXPF_API RawMode {
        private:
            struct State;
            explicit RawMode(std::unique_ptr<State> state) noexcept;
            std::unique_ptr<State> state_;
        public:
            RawMode(RawMode&& other) noexcept;
            RawMode& operator=(RawMode&& other) noexcept;
            RawMode(const RawMode&) = delete;
            RawMode& operator=(const RawMode&) = delete;
            ~RawMode();

            /// Fails when the stream is not a terminal.
            static Result<RawMode> enable(Terminal::Stream stream = Terminal::Stream::Input);

            /// Restores the previous mode early.
            Result<void> restore();
    };

}  // namespace mxpf