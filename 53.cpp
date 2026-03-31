#include <iostream>
#include <vector>
#include <string>
#include <map>
#include <memory>
#include <stdexcept>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <nlohmann/json.hpp>

using namespace std;
using json = nlohmann::json;

// Secure memory handling
template<typename T> class secure_vector : public vector<T> {
public:
    using vector<T>::vector;
    ~secure_vector() { secure_clean(); }
    void secure_clean() { OPENSSL_cleanse(this->data(), this->size() * sizeof(T)); }
};

class PasswordManager {
private:
    static const size_t SALT_LEN = 16;
    static const size_t IV_LEN = 12;
    static const size_t TAG_LEN = 16;
    static const size_t KEY_LEN = 32;
    static const int ARGON2_T_COST = 3;
    static const int ARGON2_M_COST = 12*1024; // 12MB

    struct EncryptedEntry {
        secure_vector<unsigned char> ciphertext;
        secure_vector<unsigned char> salt;
        secure_vector<unsigned char> iv;
        secure_vector<unsigned char> tag;
    };

    map<string, EncryptedEntry> vault;
    secure_vector<unsigned char> master_key;

    secure_vector<unsigned char> derive_key(const string& password, 
                                          const secure_vector<unsigned char>& salt) {
        secure_vector<unsigned char> key(KEY_LEN);
        
        if (EVP_PBE_scrypt(password.c_str(), password.size(),
                          salt.data(), salt.size(),
                          ARGON2_M_COST, ARGON2_T_COST, 1,
                          key.data(), key.size()) != 1) {
            throw runtime_error("Key derivation failed");
        }
        return key;
    }

    void encrypt_entry(const string& service, const string& username,
                      const secure_vector<unsigned char>& password,
                      const secure_vector<unsigned char>& key) {
        EncryptedEntry entry;
        entry.salt.resize(SALT_LEN);
        entry.iv.resize(IV_LEN);
        
        RAND_bytes(entry.salt.data(), SALT_LEN);
        RAND_bytes(entry.iv.data(), IV_LEN);

        unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> ctx(
            EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
        
        if (EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_gcm(), 
                              nullptr, key.data(), entry.iv.data()) != 1) {
            throw runtime_error("Encryption init failed");
        }

        secure_vector<unsigned char> ciphertext(password.size() + EVP_MAX_BLOCK_LENGTH);
        int len;
        
        if (EVP_EncryptUpdate(ctx.get(), ciphertext.data(), &len, 
                            password.data(), password.size()) != 1) {
            throw runtime_error("Encryption failed");
        }
        ciphertext.resize(len);

        if (EVP_EncryptFinal_ex(ctx.get(), ciphertext.data() + len, &len) != 1) {
            throw runtime_error("Encryption finalization failed");
        }
        ciphertext.resize(ciphertext.size() + len);

        entry.tag.resize(TAG_LEN);
        if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, TAG_LEN, 
                              entry.tag.data()) != 1) {
            throw runtime_error("Tag retrieval failed");
        }

        entry.ciphertext = move(ciphertext);
        vault[service + ":" + username] = entry;
    }

    secure_vector<unsigned char> decrypt_entry(const EncryptedEntry& entry,
                                             const secure_vector<unsigned char>& key) {
        unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> ctx(
            EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);

        if (EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_gcm(), 
                             nullptr, key.data(), entry.iv.data()) != 1) {
            throw runtime_error("Decryption init failed");
        }

        secure_vector<unsigned char> plaintext(entry.ciphertext.size() + EVP_MAX_BLOCK_LENGTH);
        int len;

        if (EVP_DecryptUpdate(ctx.get(), plaintext.data(), &len, 
                            entry.ciphertext.data(), entry.ciphertext.size()) != 1) {
            throw runtime_error("Decryption failed");
        }
        plaintext.resize(len);

        if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, 
                              TAG_LEN, entry.tag.data()) != 1) {
            throw runtime_error("Tag set failed");
        }

        if (EVP_DecryptFinal_ex(ctx.get(), plaintext.data() + len, &len) != 1) {
            throw runtime_error("Authentication failed");
        }
        plaintext.resize(plaintext.size() + len);

        return plaintext;
    }

public:
    void initialize(const string& master_password) {
        secure_vector<unsigned char> salt(SALT_LEN);
        RAND_bytes(salt.data(), SALT_LEN);
        master_key = derive_key(master_password, salt);
    }

    void add_credential(const string& service, const string& username,
                       const string& password) {
        secure_vector<unsigned char> pw_vec(password.begin(), password.end());
        encrypt_entry(service, username, pw_vec, master_key);
    }

    string get_credential(const string& service, const string& username) {
        const auto& entry = vault.at(service + ":" + username);
        auto decrypted = decrypt_entry(entry, master_key);
        return string(decrypted.begin(), decrypted.end());
    }

    void lock() {
        master_key.secure_clean();
        master_key.clear();
    }

    void save_vault(const string& path) {
        json vault_json;
        for (const auto& [key, entry] : vault) {
            json entry_json;
            entry_json["salt"] = entry.salt;
            entry_json["iv"] = entry.iv;
            entry_json["ciphertext"] = entry.ciphertext;
            entry_json["tag"] = entry.tag;
            vault_json[key] = entry_json;
        }
        
        ofstream file(path, ios::binary);
        file << vault_json.dump();
    }

    void load_vault(const string& path) {
        ifstream file(path, ios::binary);
        json vault_json = json::parse(file);
        
        for (auto& [key, entry_json] : vault_json.items()) {
            EncryptedEntry entry;
            entry.salt = entry_json["salt"].get<secure_vector<unsigned char>>();
            entry.iv = entry_json["iv"].get<secure_vector<unsigned char>>();
            entry.ciphertext = entry_json["ciphertext"].get<secure_vector<unsigned char>>();
            entry.tag = entry_json["tag"].get<secure_vector<unsigned char>>();
            vault[key] = entry;
        }
    }
};

int main() {
    try {
        PasswordManager pm;
        
        // Initialize with master password
        pm.initialize("StrongMasterPassword123!");
        
        // Add credentials
        pm.add_credential("example.com", "user@example.com", "SecurePassword456$");
        pm.add_credential("bank.com", "john_doe", "V3ryS3cureP@ss");
        
        // Save vault
        pm.save_vault("vault.json");
        
        // Retrieve credential
        cout << "Bank.com password: " 
             << pm.get_credential("bank.com", "john_doe") << endl;
        
        // Lock the vault
        pm.lock();
        
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }
    return 0;
}