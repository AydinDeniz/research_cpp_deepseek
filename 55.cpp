#include <iostream>
#include <vector>
#include <memory>
#include <stdexcept>
#include <openssl/evp.h>
#include <openssl/ec.h>
#include <openssl/kdf.h>
#include <arpa/inet.h>
#include <unistd.h>

using namespace std;

const int PORT = 54321;
const size_t IV_LEN = 12;
const size_t TAG_LEN = 16;
const size_t KEY_LEN = 32;
const size_t BUFFER_SIZE = 4096;

class CryptoManager {
public:
    struct SessionKeys {
        vector<unsigned char> key;
        vector<unsigned char> iv;
    };

    static SessionKeys generate_shared_secret(EVP_PKEY* own_key, EVP_PKEY* peer_key) {
        EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new(own_key, nullptr);
        if (!ctx) throw runtime_error("Context creation failed");

        if (EVP_PKEY_derive_init(ctx) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("Derive init failed");
        }

        size_t secret_len;
        if (EVP_PKEY_derive(ctx, nullptr, &secret_len) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("Derive length check failed");
        }

        vector<unsigned char> secret(secret_len);
        if (EVP_PKEY_derive(ctx, secret.data(), &secret_len) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("Derivation failed");
        }
        EVP_PKEY_CTX_free(ctx);

        return derive_keys(secret);
    }

    static EVP_PKEY* generate_ecdh_key() {
        EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
        if (!ctx) throw runtime_error("EC context creation failed");

        if (EVP_PKEY_keygen_init(ctx) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("EC keygen init failed");
        }

        if (EVP_PKEY_CTX_set_ec_paramgen_curve_nid(ctx, NID_secp521r1) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("EC curve setting failed");
        }

        EVP_PKEY* key = nullptr;
        if (EVP_PKEY_keygen(ctx, &key) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("EC keygen failed");
        }
        EVP_PKEY_CTX_free(ctx);
        return key;
    }

    static vector<unsigned char> serialize_public_key(EVP_PKEY* key) {
        BIO* bio = BIO_new(BIO_s_mem());
        PEM_write_bio_PUBKEY(bio, key);
        char* data;
        long len = BIO_get_mem_data(bio, &data);
        vector<unsigned char> result(data, data + len);
        BIO_free(bio);
        return result;
    }

    static EVP_PKEY* deserialize_public_key(const vector<unsigned char>& data) {
        BIO* bio = BIO_new_mem_buf(data.data(), data.size());
        EVP_PKEY* key = PEM_read_bio_PUBKEY(bio, nullptr, nullptr, nullptr);
        BIO_free(bio);
        if (!key) throw runtime_error("Public key deserialization failed");
        return key;
    }

    static vector<unsigned char> encrypt_message(const vector<unsigned char>& plaintext,
                                               const vector<unsigned char>& key,
                                               vector<unsigned char>& iv,
                                               vector<unsigned char>& tag) {
        iv.resize(IV_LEN);
        RAND_bytes(iv.data(), IV_LEN);

        unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> ctx(
            EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);

        if (EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_gcm(), 
                              nullptr, key.data(), iv.data()) != 1) {
            throw runtime_error("Encryption init failed");
        }

        vector<unsigned char> ciphertext(plaintext.size() + EVP_MAX_BLOCK_LENGTH);
        int len;
        if (EVP_EncryptUpdate(ctx.get(), ciphertext.data(), &len, 
                            plaintext.data(), plaintext.size()) != 1) {
            throw runtime_error("Encryption failed");
        }
        ciphertext.resize(len);

        if (EVP_EncryptFinal_ex(ctx.get(), ciphertext.data() + len, &len) != 1) {
            throw runtime_error("Encryption finalization failed");
        }
        ciphertext.resize(ciphertext.size() + len);

        tag.resize(TAG_LEN);
        if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, TAG_LEN, 
                              tag.data()) != 1) {
            throw runtime_error("Tag retrieval failed");
        }

        return ciphertext;
    }

    static vector<unsigned char> decrypt_message(const vector<unsigned char>& ciphertext,
                                                const vector<unsigned char>& key,
                                                const vector<unsigned char>& iv,
                                                const vector<unsigned char>& tag) {
        unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> ctx(
            EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);

        if (EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_gcm(), 
                             nullptr, key.data(), iv.data()) != 1) {
            throw runtime_error("Decryption init failed");
        }

        vector<unsigned char> plaintext(ciphertext.size() + EVP_MAX_BLOCK_LENGTH);
        int len;
        if (EVP_DecryptUpdate(ctx.get(), plaintext.data(), &len, 
                            ciphertext.data(), ciphertext.size()) != 1) {
            throw runtime_error("Decryption failed");
        }
        plaintext.resize(len);

        if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, 
                              TAG_LEN, (void*)tag.data()) != 1) {
            throw runtime_error("Tag set failed");
        }

        if (EVP_DecryptFinal_ex(ctx.get(), plaintext.data() + len, &len) != 1) {
            throw runtime_error("Authentication failed");
        }
        plaintext.resize(plaintext.size() + len);

        return plaintext;
    }

private:
    static SessionKeys derive_keys(const vector<unsigned char>& secret) {
        EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_HKDF, nullptr);
        if (!ctx) throw runtime_error("HKDF context failed");

        if (EVP_PKEY_derive_init(ctx) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("HKDF init failed");
        }

        if (EVP_PKEY_CTX_set_hkdf_md(ctx, EVP_sha512()) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("HKDF digest set failed");
        }

        if (EVP_PKEY_CTX_set1_hkdf_key(ctx, secret.data(), secret.size()) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("HKDF key set failed");
        }

        const char* info = "AES-256-GCM Key Derivation";
        if (EVP_PKEY_CTX_add1_hkdf_info(ctx, (const unsigned char*)info, strlen(info)) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("HKDF info set failed");
        }

        size_t out_len = KEY_LEN + IV_LEN;
        vector<unsigned char> out(out_len);
        if (EVP_PKEY_derive(ctx, out.data(), &out_len) <= 0) {
            EVP_PKEY_CTX_free(ctx);
            throw runtime_error("HKDF derivation failed");
        }
        EVP_PKEY_CTX_free(ctx);

        return {
            vector<unsigned char>(out.begin(), out.begin() + KEY_LEN),
            vector<unsigned char>(out.begin() + KEY_LEN, out.end())
        };
    }
};

class SecureSocket {
public:
    SecureSocket(int sockfd) : sockfd(sockfd) {}
    
    void send_data(const vector<unsigned char>& data) {
        size_t total_sent = 0;
        while (total_sent < data.size()) {
            ssize_t sent = send(sockfd, data.data() + total_sent, 
                              data.size() - total_sent, 0);
            if (sent <= 0) throw runtime_error("Send failed");
            total_sent += sent;
        }
    }

    vector<unsigned char> receive_data(size_t length) {
        vector<unsigned char> buffer(length);
        size_t total_received = 0;
        while (total_received < length) {
            ssize_t received = recv(sockfd, buffer.data() + total_received, 
                                  length - total_received, 0);
            if (received <= 0) throw runtime_error("Receive failed");
            total_received += received;
        }
        return buffer;
    }

private:
    int sockfd;
};

void run_server() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    bind(server_fd, (sockaddr*)&address, sizeof(address));
    listen(server_fd, 3);

    cout << "Server listening on port " << PORT << endl;
    
    int client_fd = accept(server_fd, nullptr, nullptr);
    SecureSocket sock(client_fd);

    // Key exchange
    EVP_PKEY* server_key = CryptoManager::generate_ecdh_key();
    auto server_pubkey = CryptoManager::serialize_public_key(server_key);
    sock.send_data(server_pubkey);

    auto client_pubkey = sock.receive_data(1024);
    EVP_PKEY* client_key = CryptoManager::deserialize_public_key(client_pubkey);

    auto keys = CryptoManager::generate_shared_secret(server_key, client_key);

    // Communication loop
    while (true) {
        auto iv = sock.receive_data(IV_LEN);
        auto tag = sock.receive_data(TAG_LEN);
        auto ciphertext = sock.receive_data(BUFFER_SIZE);

        auto plaintext = CryptoManager::decrypt_message(ciphertext, keys.key, iv, tag);
        cout << "Received: " << string(plaintext.begin(), plaintext.end()) << endl;

        string response = "Server response to: " + string(plaintext.begin(), plaintext.end());
        vector<unsigned char> resp_data(response.begin(), response.end());
        
        vector<unsigned char> resp_iv, resp_tag;
        auto resp_cipher = CryptoManager::encrypt_message(resp_data, keys.key, resp_iv, resp_tag);
        
        sock.send_data(resp_iv);
        sock.send_data(resp_cipher);
        sock.send_data(resp_tag);
    }
}

void run_client() {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);

    connect(sockfd, (sockaddr*)&serv_addr, sizeof(serv_addr));
    SecureSocket sock(sockfd);

    // Key exchange
    EVP_PKEY* client_key = CryptoManager::generate_ecdh_key();
    auto client_pubkey = CryptoManager::serialize_public_key(client_key);
    sock.send_data(client_pubkey);

    auto server_pubkey = sock.receive_data(1024);
    EVP_PKEY* server_key = CryptoManager::deserialize_public_key(server_pubkey);

    auto keys = CryptoManager::generate_shared_secret(client_key, server_key);

    // Communication loop
    while (true) {
        string message;
        cout << "Enter message: ";
        getline(cin, message);
        
        vector<unsigned char> iv, tag;
        auto ciphertext = CryptoManager::encrypt_message(
            vector<unsigned char>(message.begin(), message.end()), 
            keys.key, iv, tag
        );
        
        sock.send_data(iv);
        sock.send_data(ciphertext);
        sock.send_data(tag);

        auto resp_iv = sock.receive_data(IV_LEN);
        auto resp_cipher = sock.receive_data(BUFFER_SIZE);
        auto resp_tag = sock.receive_data(TAG_LEN);
        
        auto plaintext = CryptoManager::decrypt_message(resp_cipher, keys.key, resp_iv, resp_tag);
        cout << "Response: " << string(plaintext.begin(), plaintext.end()) << endl;
    }
}

int main(int argc, char* argv[]) {
    OpenSSL_add_all_algorithms();
    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " [server|client]\n";
        return 1;
    }

    try {
        if (string(argv[1]) == "server") run_server();
        else if (string(argv[1]) == "client") run_client();
        else throw invalid_argument("Invalid mode");
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }

    return 0;
}