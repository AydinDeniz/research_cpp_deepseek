#include <iostream>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <sys/uio.h>
#include <sys/ptrace.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstring>
#include <cstdint>
#include <fcntl.h>
#include <link.h>
#include <elf.h>
#include <stdexcept>

class ProcessMemoryReader {
private:
    pid_t pid;
    bool attached;

    void attach_process() {
        if (ptrace(PTRACE_ATTACH, pid, nullptr, nullptr) == -1) {
            throw std::runtime_error("Attach failed: " + std::string(strerror(errno)));
        }
        waitpid(pid, nullptr, 0);
        attached = true;
    }

    void detach_process() {
        if (attached) {
            ptrace(PTRACE_DETACH, pid, nullptr, nullptr);
            attached = false;
        }
    }

public:
    ProcessMemoryReader(pid_t target_pid) : pid(target_pid), attached(false) {
        attach_process();
    }

    ~ProcessMemoryReader() {
        detach_process();
    }

    template<typename T>
    T read_memory(uintptr_t address) {
        struct iovec local[1];
        struct iovec remote[1];
        T buffer;

        local[0].iov_base = &buffer;
        local[0].iov_len = sizeof(T);
        remote[0].iov_base = reinterpret_cast<void*>(address);
        remote[0].iov_len = sizeof(T);

        ssize_t bytes_read = process_vm_readv(pid, local, 1, remote, 1, 0);
        if (bytes_read != sizeof(T)) {
            throw std::runtime_error("Read failed: " + std::string(strerror(errno)));
        }

        return buffer;
    }

    std::vector<uint8_t> read_memory(uintptr_t address, size_t size) {
        std::vector<uint8_t> buffer(size);
        struct iovec local[1];
        struct iovec remote[1];

        local[0].iov_base = buffer.data();
        local[0].iov_len = size;
        remote[0].iov_base = reinterpret_cast<void*>(address);
        remote[0].iov_len = size;

        ssize_t bytes_read = process_vm_readv(pid, local, 1, remote, 1, 0);
        if (bytes_read != static_cast<ssize_t>(size)) {
            throw std::runtime_error("Partial read: " + std::to_string(bytes_read) + 
                                   " of " + std::to_string(size));
        }

        return buffer;
    }

    uintptr_t get_module_base(const std::string& module_name) {
        std::ifstream maps("/proc/" + std::to_string(pid) + "/maps");
        std::string line;

        while (std::getline(maps, line)) {
            if (line.find(module_name) != std::string::npos) {
                size_t dash = line.find('-');
                return std::stoul(line.substr(0, dash), nullptr, 16);
            }
        }
        throw std::runtime_error("Module not found: " + module_name);
    }
};
// Add support for complex types:
template<typename T>
T read_struct(uintptr_t address) {
    return read_memory<T>(address);
}
int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <pid> <address>\n";
        return 1;
    }

    try {
        pid_t target_pid = std::stoi(argv[1]);
        uintptr_t address = std::stoul(argv[2], nullptr, 16);

        ProcessMemoryReader reader(target_pid);
        
        // Example: Read 4-byte integer
        int value = reader.read_memory<int>(address);
        std::cout << "Read value: " << value << std::endl;

        // Example: Read 256 bytes
        auto memory_dump = reader.read_memory(address, 256);
        std::cout << "First 16 bytes: ";
        for (size_t i = 0; i < 16; ++i) {
            printf("%02x ", memory_dump[i]);
        }
        std::cout << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}