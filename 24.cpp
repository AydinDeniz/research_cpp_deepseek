#include <cstdio>
#include <string>
#include <memory>
#include <stdexcept>
#include <array>

std::string execute_command(const std::string& cmd) {
    constexpr std::size_t buffer_size = 128;
    std::array<char, buffer_size> buffer;
    std::string result;
    
    // Use RAII to ensure proper pipe closure
    std::unique_ptr<FILE, decltype(&pclose)> pipe(
        popen(cmd.c_str(), "r"), 
        pclose
    );
    
    if (!pipe) {
        throw std::runtime_error("popen() failed!");
    }

    // Read output chunk by chunk
    while (fgets(buffer.data(), buffer.size(), pipe.get())) {
        result += buffer.data();
    }

    return result;
}

// Example usage:
#include <iostream>
int main() {
    try {
        std::string output = execute_command("ping -c 4 example.com");
        std::cout << "Command output:\n" << output << "\n";
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
    }
    return 0;
}