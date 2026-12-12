
#include <MXPF/process.hxx>

#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>

#include "internal.hxx"

extern "C" {
    extern char** environ;
}

namespace MXPF {
    namespace {

        using detail::last_error;
        using detail::UniqueFd;

        struct Pipe {
            UniqueFd read;
            UniqueFd write;
        };

        Result<Pipe> make_pipe() {
            int fds[2];
            #if defined(__linux__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
                if (::pipe2(fds, O_CLOEXEC) != 0) return last_error();
            #else
                if (::pipe(fds) != 0) return last_error();
                detail::set_cloexec(fds[0]);
                detail::set_cloexec(fds[1]);
            #endif
            Pipe pipe;
            pipe.read.reset(fds[0]);
            pipe.write.reset(fds[1]);
            return pipe;
        }

        // Blocks SIGPIPE on this thread so that writing to a child that already exited
        // yields EPIPE instead of killing us; a pending SIGPIPE is consumed on exit.
        class SigPipeGuard {
            private:
                sigset_t set_{};
                sigset_t old_{};
                bool was_blocked_ = false;
            public:
                SigPipeGuard() {
                    sigemptyset(&set_);
                    sigaddset(&set_, SIGPIPE);
                    pthread_sigmask(SIG_BLOCK, &set_, &old_);
                    was_blocked_ = sigismember(&old_, SIGPIPE) == 1;
                }
                ~SigPipeGuard() {
                    if (!was_blocked_) {
                    sigset_t pending;
                    sigemptyset(&pending);
                    sigpending(&pending);
                    if (sigismember(&pending, SIGPIPE) == 1) {
                        int ignored = 0;
                        sigwait(&set_, &ignored);
                    }
                    }
                    pthread_sigmask(SIG_SETMASK, &old_, nullptr);
                }
                SigPipeGuard(const SigPipeGuard&) = delete;
                SigPipeGuard& operator=(const SigPipeGuard&) = delete;
        };

        // Finds the executable the same way execvp would, before forking, so that
        // "not found" is reported precisely and the child never has to search.
        Result<std::string> resolve_program(const std::string& program) {
            if (program.empty()) return Error(ErrorCode::InvalidArgument, "empty program name");
            if (program.find('/') != std::string::npos) return program;

            const char* path_env = std::getenv("PATH");
            const std::string path = path_env != nullptr ? path_env : "/usr/local/bin:/usr/bin:/bin";
            std::size_t start = 0;
            while (start <= path.size()) {
                std::size_t end = path.find(':', start);
                if (end == std::string::npos) end = path.size();
                std::string dir = path.substr(start, end - start);
                if (dir.empty()) dir = ".";
                std::string candidate = dir + "/" + program;
                struct stat st;
                if (::stat(candidate.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
                    ::access(candidate.c_str(), X_OK) == 0) {
                return candidate;
                }
                start = end + 1;
            }
            return Error(ErrorCode::NotFound, "program not found in PATH: " + program, ENOENT);
        }

        std::vector<std::string> build_environment(const ProcessOptions& options) {
            std::vector<std::string> out;
            if (!options.clear_env) {
                for (char** e = environ; e != nullptr && *e != nullptr; ++e) out.emplace_back(*e);
            }
            for (const auto& [name, value] : options.env) {
                const std::string prefix = name + "=";
                out.erase(std::remove_if(out.begin(), out.end(),
                                        [&](const std::string& s) { return s.compare(0, prefix.size(), prefix) == 0; }),
                        out.end());
                out.push_back(prefix + value);
            }
            return out;
        }

        std::vector<char*> to_pointers(std::vector<std::string>& strings) {
            std::vector<char*> out;
            out.reserve(strings.size() + 1);
            for (std::string& s : strings) out.push_back(s.data());
            out.push_back(nullptr);
            return out;
        }

        // Only async-signal-safe calls are allowed between fork() and exec().
        [[noreturn]] void child_fail(int report_fd) {
            const int saved = errno;
            const ssize_t ignored = ::write(report_fd, &saved, sizeof saved);
            (void)ignored;
            ::_exit(127);
        }

        Result<int> reap(pid_t pid) {
            int status = 0;
            for (;;) {
                const pid_t r = ::waitpid(pid, &status, 0);
                if (r == pid) return status;
                if (r < 0 && errno != EINTR) return last_error();
            }
        }

        void kill_and_reap(pid_t pid) {
            ::kill(pid, SIGKILL);
            (void)reap(pid);
        }

    }  // namespace

    Result<ProcessResult> Process::run(const std::string& program, const ProcessOptions& options) {
        Result<std::string> resolved = resolve_program(program);
        if (!resolved.ok()) return resolved.error();

        // Everything the child needs is prepared before fork(): no allocation afterwards.
        std::vector<std::string> arg_storage;
        arg_storage.push_back(program);
        arg_storage.insert(arg_storage.end(), options.args.begin(), options.args.end());
        std::vector<char*> argv = to_pointers(arg_storage);
        std::vector<std::string> env_storage = build_environment(options);
        std::vector<char*> envp = to_pointers(env_storage);
        const char* exec_path = resolved.value().c_str();
        const char* cwd = options.working_dir ? options.working_dir->c_str() : nullptr;

        Result<Pipe> in_pipe = make_pipe();
        if (!in_pipe.ok()) return in_pipe.error();
        Result<Pipe> out_pipe = make_pipe();
        if (!out_pipe.ok()) return out_pipe.error();
        Result<Pipe> err_pipe = make_pipe();
        if (!err_pipe.ok()) return err_pipe.error();
        Result<Pipe> exec_pipe = make_pipe();  // reports exec() failures from the child
        if (!exec_pipe.ok()) return exec_pipe.error();

        Pipe in = std::move(in_pipe).value();
        Pipe out = std::move(out_pipe).value();
        Pipe err = std::move(err_pipe).value();
        Pipe exec = std::move(exec_pipe).value();

        const pid_t pid = ::fork();
        if (pid < 0) return last_error();

        if (pid == 0) {
            if (::dup2(in.read.get(), 0) < 0 || ::dup2(out.write.get(), 1) < 0 ||
                ::dup2(err.write.get(), 2) < 0) {
            child_fail(exec.write.get());
            }
            if (cwd != nullptr && ::chdir(cwd) != 0) child_fail(exec.write.get());
            ::execve(exec_path, argv.data(), envp.data());
            child_fail(exec.write.get());
        }

        // Parent: close the child's ends. The exec pipe's write end is also closed here,
        // so reading it returns EOF once the child's exec() succeeded (close-on-exec).
        in.read.reset();
        out.write.reset();
        err.write.reset();
        exec.write.reset();

        int child_errno = 0;
        ssize_t got;
        do {
            got = ::read(exec.read.get(), &child_errno, sizeof child_errno);
        } while (got < 0 && errno == EINTR);
        if (got == static_cast<ssize_t>(sizeof child_errno)) {
            (void)reap(pid);
            return Error::from_native(child_errno);
        }
        exec.read.reset();

        SigPipeGuard sigpipe_guard;
        detail::set_nonblocking(in.write.get(), true);

        const bool has_deadline = options.timeout.has_value();
        const Nanoseconds deadline = has_deadline ? Clock::monotonic() + *options.timeout : Nanoseconds::zero();

        std::string captured_out;
        std::string captured_err;
        std::size_t input_offset = 0;
        if (options.input.empty()) in.write.reset();  // child sees EOF on stdin immediately

        auto drain = [](UniqueFd& fd, std::string& into) {
            char buffer[4096];
            const ssize_t n = ::read(fd.get(), buffer, sizeof buffer);
            if (n > 0) {
            into.append(buffer, static_cast<std::size_t>(n));
            } else if (n == 0 || (errno != EINTR && errno != EAGAIN)) {
            fd.reset();
            }
        };

        while (out.read.valid() || err.read.valid()) {
            pollfd fds[3];
            nfds_t count = 0;
            int out_index = -1, err_index = -1, in_index = -1;
            if (out.read.valid()) {
            out_index = static_cast<int>(count);
            fds[count++] = pollfd{out.read.get(), POLLIN, 0};
            }
            if (err.read.valid()) {
            err_index = static_cast<int>(count);
            fds[count++] = pollfd{err.read.get(), POLLIN, 0};
            }
            if (in.write.valid()) {
            in_index = static_cast<int>(count);
            fds[count++] = pollfd{in.write.get(), POLLOUT, 0};
            }

            int wait_ms = -1;
            if (has_deadline) {
            const Nanoseconds remaining = deadline - Clock::monotonic();
            if (remaining <= Nanoseconds::zero()) {
                kill_and_reap(pid);
                return Error(ErrorCode::Timeout, "process timed out: " + program);
            }
            wait_ms = static_cast<int>(
                std::min<long long>((remaining.count() + 999'999) / 1'000'000, INT_MAX));
            }

            const int rc = ::poll(fds, count, wait_ms);
            if (rc < 0) {
            if (errno == EINTR) continue;
            const Error error = last_error();
            kill_and_reap(pid);
            return error;
            }
            if (rc == 0) continue;  // re-check the deadline

            if (out_index >= 0 && fds[out_index].revents != 0) drain(out.read, captured_out);
            if (err_index >= 0 && fds[err_index].revents != 0) drain(err.read, captured_err);
            if (in_index >= 0 && fds[in_index].revents != 0) {
            if ((fds[in_index].revents & (POLLERR | POLLHUP)) != 0) {
                in.write.reset();  // the child closed its stdin
            } else {
                const ssize_t n = ::write(in.write.get(), options.input.data() + input_offset,
                                        options.input.size() - input_offset);
                if (n > 0) {
                input_offset += static_cast<std::size_t>(n);
                if (input_offset == options.input.size()) in.write.reset();
                } else if (n < 0 && errno != EINTR && errno != EAGAIN) {
                in.write.reset();
                }
            }
            }
        }
        in.write.reset();

        // Both output pipes are closed; wait for the process (still honouring the timeout).
        int status = 0;
        if (!has_deadline) {
            Result<int> waited = reap(pid);
            if (!waited.ok()) return waited.error();
            status = waited.value();
        } else {
            for (;;) {
            const pid_t r = ::waitpid(pid, &status, WNOHANG);
            if (r == pid) break;
            if (r < 0 && errno != EINTR) return last_error();
            if (Clock::monotonic() >= deadline) {
                kill_and_reap(pid);
                return Error(ErrorCode::Timeout, "process timed out: " + program);
            }
            Clock::sleep_for(std::chrono::milliseconds(2));
            }
        }

        ProcessResult result;
        if (WIFEXITED(status)) {
            result.exit_code = WEXITSTATUS(status);
        } else if (WIFSIGNALED(status)) {
            result.term_signal = WTERMSIG(status);
        }
        result.output = std::move(captured_out);
        result.error_output = std::move(captured_err);
        return result;
    }

    std::uint64_t Process::current_id() noexcept { return static_cast<std::uint64_t>(::getpid()); }

}  // namespace mxpf