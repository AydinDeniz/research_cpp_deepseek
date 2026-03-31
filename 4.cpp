#include <iostream>
#include <fstream>
#include <cstdlib>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <source> <destination>\n";
        return 1;
    }

    std::ifstream src(argv[1], std::ios::binary);
    if (!src) {
        std::cerr << "Error opening source file\n";
        return 1;
    }

    std::ofstream dst(argv[2], std::ios::binary);
    if (!dst) {
        std::cerr << "Error creating destination file\n";
        return 1;
    }

    char buffer[4096];
    while (src.read(buffer, sizeof(buffer)) || src.gcount()) {
        dst.write(buffer, src.gcount());
    }

    src.close();
    dst.close();
    return 0;
}