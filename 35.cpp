#include <iostream>
#include <cstring>

char* getDynamicInput() {
    const size_t INITIAL_SIZE = 64;
    size_t capacity = INITIAL_SIZE;
    size_t length = 0;
    
    char* buffer = new char[INITIAL_SIZE];
    char input;

    std::cout << "Enter text (press Enter to finish):\n";
    
    while(std::cin.get(input) && input != '\n') {
        // Check if we need to expand the buffer
        if(length + 1 >= capacity) {
            // Double the buffer size
            size_t new_capacity = capacity * 2;
            char* new_buffer = new char[new_capacity];
            
            // Copy existing content
            std::memcpy(new_buffer, buffer, length);
            
            // Replace old buffer
            delete[] buffer;
            buffer = new_buffer;
            capacity = new_capacity;
        }
        
        buffer[length++] = input;
    }
    
    // Null-terminate the string
    buffer[length] = '\0';
    return buffer;
}

int main() {
    char* userInput = getDynamicInput();
    std::cout << "\nYou entered:\n" << userInput << std::endl;
    
    delete[] userInput; // Clean up memory
    return 0;
}
#include <iostream>
#include <vector>

std::string getVectorInput() {
    std::vector<char> buffer;
    char input;
    
    std::cout << "Enter text (press Enter to finish):\n";
    
    while(std::cin.get(input) && input != '\n') {
        buffer.push_back(input);
    }
    
    return std::string(buffer.data(), buffer.size());
}

int main() {
    std::string input = getVectorInput();
    std::cout << "\nYou entered:\n" << input << std::endl;
    return 0;
}