#include <iostream>
#include <fstream>
#include <cctype>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <filename>\n";
        return 1;
    }

    std::ifstream file(argv[1]);
    if (!file) {
        std::cerr << "Error opening file: " << argv[1] << '\n';
        return 1;
    }

    int lines = 0, words = 0, chars = 0;
    bool in_word = false;
    char c, last = '\0';

    while (file.get(c)) {
        chars++;
        last = c;

        if (c == '\n') lines++;
        
        if (std::isspace(c)) {
            in_word = false;
        } else {
            if (!in_word) words++;
            in_word = true;
        }
    }

    if (chars > 0 && last != '\n') lines++;

    std::cout << "Lines: " << lines << "\n";
    std::cout << "Words: " << words << "\n";
    std::cout << "Characters: " << chars << "\n";
}