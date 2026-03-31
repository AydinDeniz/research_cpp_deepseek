#include <iostream>
#include <string>
#include <vector>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <endian.h>

#pragma pack(push, 1)
struct DNSHeader {
    uint16_t id;
    uint16_t flags;
    uint16_t qdcount;
    uint16_t ancount;
    uint16_t nscount;
    uint16_t arcount;
};
#pragma pack(pop)

struct DNSQuestion {
    std::string qname;
    uint16_t qtype;
    uint16_t qclass;
};

class DNSClient {
public:
    DNSClient(const std::string& dns_server, int timeout_sec = 5) 
        : server_addr(dns_server), timeout(timeout_sec) {
        sockfd = socket(AF_INET, SOCK_DGRAM, 0);
        if(sockfd < 0) throw std::runtime_error("Socket creation failed");
        
        struct timeval tv{timeout, 0};
        setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        
        server.sin_family = AF_INET;
        server.sin_port = htons(53);
        inet_pton(AF_INET, server_addr.c_str(), &server.sin_addr);
    }

    ~DNSClient() {
        close(sockfd);
    }

    std::vector<std::string> resolve(const std::string& domain) {
        std::vector<uint8_t> request = build_request(domain);
        send_query(request);
        return parse_response(receive_response());
    }

private:
    int sockfd;
    std::string server_addr;
    struct sockaddr_in server;
    int timeout;

    std::vector<uint8_t> build_request(const std::string& domain) {
        DNSHeader header{};
        header.id = htons(0x1234);
        header.flags = htons(0x0100); // Recursion desired
        header.qdcount = htons(1);
        
        std::vector<uint8_t> packet(
            reinterpret_cast<uint8_t*>(&header),
            reinterpret_cast<uint8_t*>(&header) + sizeof(DNSHeader)
        );
        
        // Encode domain name
        size_t start = 0;
        while(true) {
            size_t dot = domain.find('.', start);
            if(dot == std::string::npos) {
                packet.push_back(domain.length() - start);
                packet.insert(packet.end(), 
                    domain.begin() + start, domain.end());
                break;
            }
            packet.push_back(dot - start);
            packet.insert(packet.end(), 
                domain.begin() + start, domain.begin() + dot);
            start = dot + 1;
        }
        packet.push_back(0); // End of QNAME
        
        // QTYPE and QCLASS
        uint16_t qtype = htons(1); // A record
        uint16_t qclass = htons(1); // IN class
        packet.insert(packet.end(), 
            reinterpret_cast<uint8_t*>(&qtype),
            reinterpret_cast<uint8_t*>(&qtype) + 2);
        packet.insert(packet.end(), 
            reinterpret_cast<uint8_t*>(&qclass),
            reinterpret_cast<uint8_t*>(&qclass) + 2);
        
        return packet;
    }

    void send_query(const std::vector<uint8_t>& packet) {
        if(sendto(sockfd, packet.data(), packet.size(), 0,
            (struct sockaddr*)&server, sizeof(server)) < 0) {
            throw std::runtime_error("Send failed");
        }
    }

    std::vector<uint8_t> receive_response() {
        std::vector<uint8_t> buffer(512);
        socklen_t len = sizeof(server);
        ssize_t bytes = recvfrom(sockfd, buffer.data(), buffer.size(), 0,
            (struct sockaddr*)&server, &len);
        if(bytes < 0) throw std::runtime_error("Receive timeout");
        buffer.resize(bytes);
        return buffer;
    }

    std::string parse_name(const uint8_t*& ptr, const uint8_t* start) {
        std::string name;
        while(*ptr) {
            if((*ptr & 0xC0) == 0xC0) { // Compression pointer
                uint16_t offset = ntohs(*reinterpret_cast<const uint16_t*>(ptr)) & 0x3FFF;
                ptr = start + offset;
                continue;
            }
            
            size_t len = *ptr++;
            name.append(reinterpret_cast<const char*>(ptr), len);
            name += '.';
            ptr += len;
        }
        ptr++; // Skip final 0
        if(!name.empty()) name.pop_back(); // Remove trailing dot
        return name;
    }

    std::vector<std::string> parse_response(const std::vector<uint8_t>& response) {
        const DNSHeader* header = reinterpret_cast<const DNSHeader*>(response.data());
        const uint8_t* ptr = response.data() + sizeof(DNSHeader);
        std::vector<std::string> addresses;
        
        // Skip questions
        for(int i = 0; i < ntohs(header->qdcount); i++) {
            parse_name(ptr, response.data());
            ptr += 4; // Skip QTYPE and QCLASS
        }
        
        // Process answers
        for(int i = 0; i < ntohs(header->ancount); i++) {
            parse_name(ptr, response.data());
            uint16_t type = ntohs(*reinterpret_cast<const uint16_t*>(ptr));
            ptr += 2; // TYPE
            ptr += 2; // CLASS
            ptr += 4; // TTL
            uint16_t rdlength = ntohs(*reinterpret_cast<const uint16_t*>(ptr));
            ptr += 2;
            
            if(type == 1 && rdlength == 4) { // A record
                char ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, ptr, ip, sizeof(ip));
                addresses.emplace_back(ip);
            }
            ptr += rdlength;
        }
        
        return addresses;
    }
};

int main(int argc, char* argv[]) {
    try {
        if(argc != 2) {
            std::cerr << "Usage: " << argv[0] << " <domain>\n";
            return 1;
        }
        
        DNSClient client("8.8.8.8"); // Google DNS
        auto ips = client.resolve(argv[1]);
        
        std::cout << "IP addresses for " << argv[1] << ":\n";
        for(const auto& ip : ips) {
            std::cout << "  " << ip << "\n";
        }
    }
    catch(const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}