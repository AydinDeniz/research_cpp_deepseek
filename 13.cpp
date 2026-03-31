#include <iostream>
#include <string>
#include <algorithm>

#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

// Cross-platform password input with hidden characters
std::string getHiddenInput(const std::string& prompt) {
    std::cout << prompt;
    std::string input;
    
#ifdef _WIN32
    char ch;
    while ((ch = _getch()) != '\r') {
        if (ch == '\b') { // Handle backspace
            if (!input.empty()) {
                input.pop_back();
                std::cout << "\b \b";
            }
        } else {
            input += ch;
            std::cout << '*';
        }
    }
#else
    termios oldt;
    tcgetattr(STDIN_FILENO, &oldt);
    termios newt = oldt;
    newt.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    std::getline(std::cin, input);
    
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif
    std::cout << std::endl;
    return input;
}

bool validateCredentials(const std::string& username, const std::string& password) {
    // Basic validation rules
    const size_t MIN_PASSWORD_LENGTH = 8;
    
    return !username.empty() &&
           username.find(' ') == std::string::npos &&
           password.length() >= MIN_PASSWORD_LENGTH &&
           std::any_of(password.begin(), password.end(), ::isdigit) &&
           std::any_of(password.begin(), password.end(), ::isalpha);
}

int main() {
    std::string username, password;
    
    std::cout << "=== Login System ===\n";
    std::cout << "Enter username: ";
    std::getline(std::cin, username);
    
    password = getHiddenInput("Enter password: ");

    if (validateCredentials(username, password)) {
        std::cout << "\nWelcome, " << username << "!\n";
        std::cout << "You have successfully logged in.\n";
    } else {
        std::cerr << "\nError: Invalid credentials or password requirements not met!\n";
        std::cerr << "Password must be:\n";
        std::cerr << "- At least 8 characters\n";
        std::cerr << "- Contain both letters and numbers\n";
        std::cerr << "- No spaces in username\n";
        return 1;
    }

    return 0;
}