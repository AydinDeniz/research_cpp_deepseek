#include <iostream>
#include <string>
#include <fcntl.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>

class SharedMemoryManager {
public:
    SharedMemoryManager(const std::string& name, size_t size, bool owner = false)
        : name_(name), size_(size), owner_(owner) {
        // Create or open shared memory
        int flags = owner ? (O_CREAT | O_RDWR) : O_RDWR;
        shm_fd_ = shm_open(name_.c_str(), flags, 0666);
        if (shm_fd_ == -1) {
            throw std::runtime_error("shm_open failed: " + std::string(strerror(errno)));
        }

        // Configure size if owner
        if (owner && ftruncate(shm_fd_, size_) == -1) {
            close(shm_fd_);
            throw std::runtime_error("ftruncate failed: " + std::string(strerror(errno)));
        }

        // Memory map the shared memory
        data_ = mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd_, 0);
        if (data_ == MAP_FAILED) {
            close(shm_fd_);
            throw std::runtime_error("mmap failed: " + std::string(strerror(errno)));
        }

        // Create/open semaphore
        sem_ = sem_open(("/" + name_).c_str(), owner ? (O_CREAT | O_EXCL) : 0, 0666, 1);
        if (sem_ == SEM_FAILED) {
            munmap(data_, size_);
            close(shm_fd_);
            throw std::runtime_error("sem_open failed: " + std::string(strerror(errno)));
        }
    }

    ~SharedMemoryManager() {
        sem_close(sem_);
        munmap(data_, size_);
        close(shm_fd_);
        
        if (owner_) {
            shm_unlink(name_.c_str());
            sem_unlink(("/" + name_).c_str());
        }
    }

    void write(const void* data, size_t size) {
        if (size > size_) {
            throw std::runtime_error("Data size exceeds shared memory capacity");
        }
        
        sem_wait(sem_);
        memcpy(data_, data, size);
        sem_post(sem_);
    }

    void read(void* buffer, size_t size) {
        if (size > size_) {
            throw std::runtime_error("Requested size exceeds shared memory capacity");
        }
        
        sem_wait(sem_);
        memcpy(buffer, data_, size);
        sem_post(sem_);
    }

private:
    std::string name_;
    size_t size_;
    bool owner_;
    int shm_fd_;
    void* data_;
    sem_t* sem_;
};

// Example usage
int main(int argc, char* argv[]) {
    try {
        if (argc > 1 && std::string(argv[1]) == "producer") {
            SharedMemoryManager shm("shared_mem", 1024, true);
            std::string message = "Hello from producer!";
            shm.write(message.c_str(), message.size() + 1);
            std::cout << "Message sent\n";
        } else {
            SharedMemoryManager shm("shared_mem", 1024);
            char buffer[1024];
            shm.read(buffer, sizeof(buffer));
            std::cout << "Received: " << buffer << "\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}