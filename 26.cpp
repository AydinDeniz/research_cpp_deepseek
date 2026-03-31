#include <sys/socket.h>
#include <unistd.h>
#include <utility>

class Socket {
    int fd_{-1};

public:
    // Constructor takes ownership of a socket descriptor
    explicit Socket(int sockfd = -1) noexcept : fd_(sockfd) {}

    // Destructor ensures proper cleanup
    ~Socket() noexcept {
        if (fd_ != -1) {
            ::close(fd_);
        }
    }

    // Delete copy operations
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    // Move operations
    Socket(Socket&& other) noexcept : fd_(other.fd_) {
        other.fd_ = -1;
    }

    Socket& operator=(Socket&& other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    // Access raw descriptor
    int get() const noexcept { return fd_; }

    // Release ownership of the descriptor
    int release() noexcept {
        return std::exchange(fd_, -1);
    }

    // Reset with new descriptor (closes existing if valid)
    void reset(int newfd = -1) noexcept {
        if (fd_ != -1) {
            ::close(fd_);
        }
        fd_ = newfd;
    }

    // Explicit close
    void close() noexcept {
        reset();
    }

    // Create a new socket (factory method)
    static Socket create(int domain, int type, int protocol) {
        int sockfd = ::socket(domain, type, protocol);
        if (sockfd == -1) {
            throw std::runtime_error("Socket creation failed");
        }
        return Socket(sockfd);
    }
};
void handle_connection(int sockfd) {
    Socket conn(sockfd);  // Take ownership
    // Use conn.get() for operations
    // Socket closed automatically when function returns
}

int main() {
    Socket listen_sock = Socket::create(AF_INET, SOCK_STREAM, 0);
    // ... bind/listen ...
    
    while (true) {
        int clientfd = accept(listen_sock.get(), nullptr, nullptr);
        if (clientfd != -1) {
            handle_connection(clientfd);
        }
    }
}