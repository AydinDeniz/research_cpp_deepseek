#include <iostream>
#include <string>
#include <cstring>

void reverseStringWithBuffer() {
    std::string input;
    std::cout << "Enter a string: ";
    std::getline(std::cin, input);
    
    const size_t length = input.length();
    char* buffer = new char[length + 1]; // +1 for null terminator
    
    // Fill buffer in reverse order
    for(size_t i = 0; i < length; ++i) {
        buffer[i] = input[length - 1 - i];
    }
    buffer[length] = '\0'; // Null-terminate
    
    std::cout << "Reversed string: " << buffer << std::endl;
    
    delete[] buffer; // Clean up memory
}

int main() {
    reverseStringWithBuffer();
    return 0;
}
void reverseStringFixedBuffer() {
    const int MAX_SIZE = 256;
    char buffer[MAX_SIZE];
    
    std::cout << "Enter string (max 255 chars): ";
    std::cin.getline(buffer, MAX_SIZE);
    
    const size_t length = strlen(buffer);
    for(size_t i = 0; i < length/2; ++i) {
        std::swap(buffer[i], buffer[length-1-i]);
    }
    
    std::cout << "Reversed: " << buffer << std::endl;
}