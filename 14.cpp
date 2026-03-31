#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>
#include <sys/socket.h>
#include <unistd.h>

// Helper function to read complete JSON data from socket
std::string readJsonFromSocket(int sockfd, size_t max_size = 4096) {
    std::string json_data;
    char buffer[1024];
    size_t total_received = 0;

    while (total_received < max_size) {
        ssize_t bytes_read = recv(sockfd, buffer, sizeof(buffer), 0);
        if (bytes_read <= 0) {
            if (bytes_read == 0) break; // Connection closed
            throw std::runtime_error("Socket read error");
        }

        json_data.append(buffer, bytes_read);
        total_received += bytes_read;

        // Attempt early parse to check completeness
        try {
            nlohmann::json::parse(json_data);
            break; // Valid JSON received
        } catch (const nlohmann::json::parse_error&) {
            // Continue reading more data
        }
    }

    return json_data;
}

// Main parsing function with field extraction
std::unordered_map<std::string, std::string> parseJsonFields(
    int sockfd, 
    const std::vector<std::string>& required_fields
) {
    std::unordered_map<std::string, std::string> result;
    
    try {
        // Read and parse JSON
        std::string json_str = readJsonFromSocket(sockfd);
        auto json_data = nlohmann::json::parse(json_str);

        // Extract required fields
        for (const auto& field : required_fields) {
            if (json_data.contains(field)) {
                if (json_data[field].is_string()) {
                    result[field] = json_data[field].get<std::string>();
                } else {
                    result[field] = json_data[field].dump();
                }
            } else {
                result[field] = "MISSING_FIELD";
            }
        }
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("JSON processing failed: ") + e.what());
    }

    return result;
}

// Example usage with socket connection
int main() {
    // Assume connected socket (from previous examples)
    int sockfd = /* socket connection setup */;
    
    try {
        std::vector<std::string> fields{"username", "email", "status"};
        auto extracted = parseJsonFields(sockfd, fields);
        
        std::cout << "Extracted fields:\n";
        for (const auto& [key, value] : extracted) {
            std::cout << key << ": " << value << "\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        close(sockfd);
        return 1;
    }

    close(sockfd);
    return 0;
}