#include <iostream>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <cctype>

namespace fs = std::filesystem;

struct FileInfo {
    fs::path path;
    uintmax_t size;
};

// Convert size to human-readable format
std::string format_size(uintmax_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double size = bytes;
    int unit = 0;

    while (size >= 1024 && unit < 4) {
        size /= 1024;
        unit++;
    }

    std::stringstream ss;
    ss << std::fixed << std::setprecision(2) << size << " " << units[unit];
    return ss.str();
}

// Parse size with unit suffix (e.g., 10M = 10*1024*1024)
uintmax_t parse_size(const std::string& size_str) {
    uintmax_t multiplier = 1;
    size_t end_pos = 0;
    long num = std::stol(size_str, &end_pos);

    if (end_pos < size_str.size()) {
        char unit = std::toupper(size_str[end_pos]);
        switch(unit) {
            case 'K': multiplier = 1ULL << 10; break;
            case 'M': multiplier = 1ULL << 20; break;
            case 'G': multiplier = 1ULL << 30; break;
            case 'T': multiplier = 1ULL << 40; break;
            default: throw std::invalid_argument("Invalid size unit");
        }
    }

    return num * multiplier;
}

void find_large_files(const fs::path& dir, uintmax_t threshold, 
                     std::vector<FileInfo>& results) {
    try {
        for (const auto& entry : fs::recursive_directory_iterator(dir)) {
            if (entry.is_regular_file()) {
                try {
                    auto size = entry.file_size();
                    if (size > threshold) {
                        results.push_back({entry.path(), size});
                    }
                } catch (const fs::filesystem_error&) {
                    // Skip files we can't access
                }
            }
        }
    } catch (const fs::filesystem_error&) {
        std::cerr << "Error accessing directory: " << dir << std::endl;
    }
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <directory> <min_size>\n"
                  << "Example: " << argv[0] << " /home 10M\n"
                  << "Supports units: B, K, M, G, T (case-insensitive)\n";
        return 1;
    }

    fs::path directory(argv[1]);
    if (!fs::exists(directory) || !fs::is_directory(directory)) {
        std::cerr << "Invalid directory: " << directory << std::endl;
        return 1;
    }

    uintmax_t threshold;
    try {
        threshold = parse_size(argv[2]);
    } catch (const std::exception& e) {
        std::cerr << "Invalid size format: " << e.what() << std::endl;
        return 1;
    }

    std::vector<FileInfo> large_files;
    find_large_files(directory, threshold, large_files);

    // Sort by size descending
    std::sort(large_files.begin(), large_files.end(),
        [](const FileInfo& a, const FileInfo& b) { return a.size > b.size; });

    // Print results
    std::cout << "Files larger than " << format_size(threshold) << " in "
              << directory << ":\n\n";
    std::cout << std::left << std::setw(12) << "SIZE" << " PATH\n";
    std::cout << std::string(80, '-') << '\n';

    for (const auto& file : large_files) {
        std::cout << std::setw(12) << format_size(file.size) 
                  << " " << file.path << '\n';
    }

    std::cout << "\nFound " << large_files.size() << " files\n";
    return 0;
}