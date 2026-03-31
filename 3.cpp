#include <iostream>
#include <string>
#include <cstdlib>
#include <vector>
#include <sstream>

int main() {
    std::string input;
    while (true) {
        std::cout << "cmd> ";
        std::getline(std::cin, input);
        if (input == "exit") break;

        std::istringstream iss(input);
        std::vector<std::string> args;
        std::string arg;
        while (iss >> arg) {
            args.push_back(arg);
        }

        if (args.empty()) continue;

        std::string command;
        for (const auto& a : args) {
            command += a + " ";
        }

        system(command.c_str());
    }
    return 0;
}