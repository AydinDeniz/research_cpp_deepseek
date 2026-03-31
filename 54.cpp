#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <openssl/evp.h>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

class FileIntegrityChecker {
private:
    static const size_t BUFFER_SIZE = 4096;
    static constexpr const char* HASH_ALGORITHM = "sha512";

    static std::string compute_hash(const fs::path& file_path) {
        std::ifstream file(file_path, std::ios::binary);
        if (!file) throw std::runtime_error("Cannot open file: " + file_path.string());

        EVP_MD_CTX* context = EVP_MD_CTX_new();
        if (!context) throw std::runtime_error("OpenSSL context creation failed");

        try {
            if (EVP_DigestInit_ex(context, EVP_sha512(), nullptr) != 1)
                throw std::runtime_error("Hash initialization failed");

            std::vector<char> buffer(BUFFER_SIZE);
            while (file.read(buffer.data(), BUFFER_SIZE) || file.gcount()) {
                if (EVP_DigestUpdate(context, buffer.data(), file.gcount()) != 1)
                    throw std::runtime_error("Hash update failed");
            }

            unsigned char hash[EVP_MAX_MD_SIZE];
            unsigned int length = 0;
            if (EVP_DigestFinal_ex(context, hash, &length) != 1)
                throw std::runtime_error("Hash finalization failed");

            std::stringstream ss;
            ss << std::hex << std::setfill('0');
            for (unsigned int i = 0; i < length; i++) {
                ss << std::setw(2) << static_cast<int>(hash[i]);
            }

            EVP_MD_CTX_free(context);
            return ss.str();
        }
        catch (...) {
            EVP_MD_CTX_free(context);
            throw;
        }
    }

    static json create_manifest(const fs::path& directory) {
        json manifest;
        manifest["metadata"] = {
            {"algorithm", HASH_ALGORITHM},
            {"created", std::time(nullptr)},
            {"directory", directory.string()}
        };

        for (const auto& entry : fs::directory_iterator(directory)) {
            if (entry.is_regular_file()) {
                const auto path = entry.path();
                if (path.filename() == "integrity_manifest.json") continue;
                
                try {
                    manifest["files"][path.filename().string()] = compute_hash(path);
                }
                catch (const std::exception& e) {
                    std::cerr << "Error processing " << path << ": " << e.what() << "\n";
                }
            }
        }
        return manifest;
    }

public:
    static void generate_manifest(const fs::path& directory) {
        json manifest = create_manifest(directory);
        std::ofstream outfile(directory / "integrity_manifest.json");
        outfile << manifest.dump(4);
    }

    static void verify_manifest(const fs::path& manifest_path) {
        std::ifstream infile(manifest_path);
        json manifest = json::parse(infile);
        
        const fs::path base_dir = manifest["metadata"]["directory"];
        size_t verified = 0, failed = 0, missing = 0;

        std::cout << "Verifying integrity using " << HASH_ALGORITHM << "...\n";
        
        for (auto& [filename, stored_hash] : manifest["files"].items()) {
            const fs::path file_path = base_dir / filename;
            
            if (!fs::exists(file_path)) {
                std::cerr << "Missing: " << filename << "\n";
                missing++;
                continue;
            }

            try {
                const std::string current_hash = compute_hash(file_path);
                const std::string stored_str = stored_hash.get<std::string>();

                // Constant-time comparison for security
                if (CRYPTO_memcmp(current_hash.data(), stored_str.data(), current_hash.size()) != 0) {
                    std::cerr << "Modified: " << filename << "\n";
                    failed++;
                } else {
                    verified++;
                }
            }
            catch (const std::exception& e) {
                std::cerr << "Error verifying " << filename << ": " << e.what() << "\n";
                failed++;
            }
        }

        std::cout << "\nVerification results:\n"
                  << "Verified: " << verified << "\n"
                  << "Modified: " << failed << "\n"
                  << "Missing:  " << missing << "\n"
                  << "Total:    " << (verified + failed + missing) << "\n";
    }
};

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " [generate|verify] <directory>\n";
        return 1;
    }

    const fs::path directory(argv[2]);
    const std::string command(argv[1]);

    try {
        if (command == "generate") {
            FileIntegrityChecker::generate_manifest(directory);
            std::cout << "Integrity manifest created successfully\n";
        }
        else if (command == "verify") {
            FileIntegrityChecker::verify_manifest(directory / "integrity_manifest.json");
        }
        else {
            throw std::invalid_argument("Invalid command");
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}