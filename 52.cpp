#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <openssl/hmac.h>
#include <openssl/crypto.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

class HMACManager {
private:
    static const size_t HMAC_LENGTH = 32; // SHA-256 produces 32-byte HMAC

    static std::vector<unsigned char> compute_hmac(const std::vector<unsigned char>& key, 
                                                 const std::string& data) {
        std::vector<unsigned char> digest(HMAC_LENGTH);
        unsigned int len = HMAC_LENGTH;
        
        HMAC(EVP_sha256(),
             key.data(), static_cast<int>(key.size()),
             reinterpret_cast<const unsigned char*>(data.data()), data.size(),
             digest.data(), &len);
        
        return digest;
    }

    static std::string bytes_to_hex(const std::vector<unsigned char>& bytes) {
        std::stringstream ss;
        ss << std::hex << std::setfill('0');
        for (const auto& byte : bytes) {
            ss << std::setw(2) << static_cast<int>(byte);
        }
        return ss.str();
    }

    static std::vector<unsigned char> hex_to_bytes(const std::string& hex) {
        std::vector<unsigned char> bytes;
        for (size_t i = 0; i < hex.length(); i += 2) {
            std::string byteString = hex.substr(i, 2);
            bytes.push_back(static_cast<unsigned char>(strtol(byteString.c_str(), nullptr, 16)));
        }
        return bytes;
    }

public:
    static json sign_payload(const json& payload, const std::vector<unsigned char>& key) {
        // Serialize payload to canonical JSON string
        std::string payload_str = payload.dump();
        
        // Compute HMAC
        auto hmac_bytes = compute_hmac(key, payload_str);
        
        // Create signed document
        json signed_doc;
        signed_doc["payload"] = payload;
        signed_doc["hmac"] = bytes_to_hex(hmac_bytes);
        
        return signed_doc;
    }

    static bool verify_payload(const json& signed_doc, const std::vector<unsigned char>& key) {
        try {
            // Extract components
            const json& payload = signed_doc["payload"];
            const std::string& received_hmac = signed_doc["hmac"];
            
            // Serialize payload to canonical JSON string
            std::string payload_str = payload.dump();
            
            // Compute expected HMAC
            auto computed_hmac = compute_hmac(key, payload_str);
            auto received_hmac_bytes = hex_to_bytes(received_hmac);
            
            // Constant-time comparison
            if (computed_hmac.size() != received_hmac_bytes.size()) {
                return false;
            }
            
            return CRYPTO_memcmp(computed_hmac.data(), 
                               received_hmac_bytes.data(), 
                               computed_hmac.size()) == 0;
        }
        catch (const std::exception&) {
            return false;
        }
    }

    static std::vector<unsigned char> generate_key(size_t length = 32) {
        std::vector<unsigned char> key(length);
        // In production, use proper cryptographic random generation
        for (auto& byte : key) {
            byte = static_cast<unsigned char>(rand() % 256); // Replace with RAND_bytes
        }
        return key;
    }
};

int main() {
    // Generate secure random key (use RAND_bytes in production)
    auto secret_key = HMACManager::generate_key(32);

    // Create sample payload
    json payload = {
        {"timestamp", 1625097600},
        {"user", "admin"},
        {"action", "update_config"},
        {"parameters", {{"timeout", 30}, {"retries", 3}}}
    };

    // Sign the payload
    json signed_payload = HMACManager::sign_payload(payload, secret_key);
    std::cout << "Signed payload:\n" << signed_payload.dump(2) << "\n\n";

    // Verify original payload
    bool valid = HMACManager::verify_payload(signed_payload, secret_key);
    std::cout << "Verification (valid): " << std::boolalpha << valid << "\n";

    // Tamper with the payload
    json tampered = signed_payload;
    tampered["payload"]["action"] = "delete_database";
    
    // Verify tampered payload
    bool tampered_valid = HMACManager::verify_payload(tampered, secret_key);
    std::cout << "Verification (tampered): " << tampered_valid << "\n";

    return 0;
}