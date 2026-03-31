#include <iostream>
#include <filesystem>
#include <zip.h>
#include <string>
#include <vector>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#endif

namespace fs = std::filesystem;

class DirectoryZipper {
public:
    bool zipDirectory(const std::string& source_dir, const std::string& output_file) {
        int err = 0;
        zip* archive = zip_open(output_file.c_str(), ZIP_CREATE | ZIP_TRUNCATE, &err);
        if (!archive) {
            std::cerr << "Failed to create zip archive: " << err << std::endl;
            return false;
        }

        try {
            for (const auto& entry : fs::recursive_directory_iterator(source_dir)) {
                if (entry.is_regular_file()) {
                    addFileToZip(archive, entry.path(), source_dir);
                }
            }
        } catch (const fs::filesystem_error& e) {
            std::cerr << "Filesystem error: " << e.what() << std::endl;
            zip_close(archive);
            return false;
        }

        if (zip_close(archive) != 0) {
            std::cerr << "Failed to finalize zip archive" << std::endl;
            return false;
        }

        return true;
    }

private:
    void addFileToZip(zip* archive, const fs::path& file_path, const fs::path& root_dir) {
        std::string archive_path = fs::relative(file_path, root_dir).generic_string();
        
        zip_source* source = zip_source_file(archive, file_path.string().c_str(), 0, 0);
        if (!source) {
            throw std::runtime_error("Failed to create zip source for file: " + file_path.string());
        }

        if (zip_file_add(archive, archive_path.c_str(), source, ZIP_FL_ENC_UTF_8) < 0) {
            zip_source_free(source);
            throw std::runtime_error("Failed to add file to zip: " + file_path.string());
        }
    }
};

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cout << "Usage: " << argv[0] << " <source_directory> <output_zip>" << std::endl;
        return 1;
    }

    DirectoryZipper zipper;
    if (zipper.zipDirectory(argv[1], argv[2])) {
        std::cout << "Successfully created archive: " << argv[2] << std::endl;
    } else {
        std::cerr << "Failed to create archive" << std::endl;
        return 1;
    }

    return 0;
}