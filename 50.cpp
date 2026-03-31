#include <iostream>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/mount.h>
#include <sys/resource.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <seccomp.h>
#include <fcntl.h>
#include <limits.h>

namespace Sandbox {
    constexpr size_t MAX_OUTPUT_SIZE = 4096;
    constexpr int TIME_LIMIT_SEC = 5;
    constexpr size_t MEMORY_LIMIT_MB = 256;

    struct Result {
        int status;
        std::string output;
        bool timeout;
        size_t memory_used;
    };

    void setup_environment(const std::string& rootfs) {
        // Create new namespaces
        syscall(SYS_unshare, CLONE_NEWNS | CLONE_NEWPID | CLONE_NEWNET | CLONE_NEWUTS);
        
        // Mount procfs
        mkdir((rootfs + "/proc").c_str(), 0755);
        mount("proc", (rootfs + "/proc").c_str(), "proc", 0, nullptr);

        // Create chroot jail
        chroot(rootfs.c_str());
        chdir("/");
    }

    void setup_seccomp() {
        scmp_filter_ctx ctx = seccomp_init(SCMP_ACT_KILL);
        
        // Allow minimal syscalls
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(exit_group), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(read), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(write), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(openat), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(fstat), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(close), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(brk), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(arch_prctl), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(mmap), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(munmap), 0);
        seccomp_rule_add(ctx, SCMP_ACT_ALLOW, SCMP_SYS(execve), 0);
        
        seccomp_load(ctx);
        seccomp_release(ctx);
    }

    Result execute(const std::string& code) {
        Result result;
        int pipefd[2];
        pipe2(pipefd, O_CLOEXEC);

        pid_t pid = fork();
        if (pid == 0) { // Child
            // Set up resource limits
            struct rlimit rlim;
            rlim.rlim_cur = rlim.rlim_max = TIME_LIMIT_SEC;
            setrlimit(RLIMIT_CPU, &rlim);
            
            rlim.rlim_cur = rlim.rlim_max = MEMORY_LIMIT_MB * 1024 * 1024;
            setrlimit(RLIMIT_AS, &rlim);

            // Create temporary directory
            char tempdir[] = "/tmp/sandbox-XXXXXX";
            mkdtemp(tempdir);
            
            // Write code to file
            std::ofstream src(tempdir + std::string("/code.cpp"));
            src << code;
            src.close();

            // Compile code with security flags
            std::string cmd = "/usr/bin/g++ " + std::string(tempdir) + "/code.cpp "
                "-o " + std::string(tempdir) + "/a.out "
                "-fstack-protector-all -Wl,-z,noexecstack -nostdlib";
            
            if (system(cmd.c_str()) != 0) {
                exit(EXIT_FAILURE);
            }

            // Set up sandbox environment
            setup_environment(tempdir);
            setup_seccomp();

            // Redirect output
            dup2(pipefd[1], STDOUT_FILENO);
            dup2(pipefd[1], STDERR_FILENO);
            close(pipefd[0]);

            // Execute the program
            execl("/a.out", "/a.out", nullptr);
            exit(EXIT_FAILURE);
        } 
        else { // Parent
            close(pipefd[1]);
            char buffer[MAX_OUTPUT_SIZE + 1];
            ssize_t bytes_read;
            std::ostringstream output;

            // Read output with timeout
            fd_set readfds;
            struct timeval timeout {.tv_sec = TIME_LIMIT_SEC, .tv_usec = 0};
            
            while ((bytes_read = read(pipefd[0], buffer, MAX_OUTPUT_SIZE)) > 0) {
                output.write(buffer, bytes_read);
                if (output.tellp() > MAX_OUTPUT_SIZE) break;
            }

            // Wait for process
            int status;
            pid_t waited = waitpid(pid, &status, WNOHANG);
            if (waited == 0) {
                kill(pid, SIGKILL);
                result.timeout = true;
            }
            else {
                result.status = WEXITSTATUS(status);
            }

            result.output = output.str();
            close(pipefd[0]);
            
            // Cleanup
            std::string cleanup_cmd = "rm -rf " + std::string(tempdir);
            system(cleanup_cmd.c_str());
            
            return result;
        }
    }
}

int main() {
    std::string code = R"(
        int main() {
            volatile int* ptr = new int;
            *ptr = 42;
            delete ptr;
            return 0;
        }
    )";

    auto result = Sandbox::execute(code);
    
    std::cout << "Execution result:\n"
              << "Status: " << result.status << "\n"
              << "Timeout: " << (result.timeout ? "Yes" : "No") << "\n"
              << "Output: " << result.output << "\n"
              << "Memory used: " << result.memory_used << " KB\n";

    return 0;
}