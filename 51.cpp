#include <iostream>
#include <memory>
#include <vector>
#include <stdexcept>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/err.h>

class RSAWrapper {
private:
    using EVP_PKEY_ptr = std::unique_ptr<EVP_PKEY, decltype(&::EVP_PKEY_free)>;
    using BIO_ptr = std::unique_ptr<BIO, decltype(&::BIO_free)>;

    EVP_PKEY_ptr pkey_;
    const int key_bits_ = 2048;
    const int padding_ = RSA_PKCS1_OAEP_PADDING;

    void handle_openssl_error(const std::string& msg) {
        char err_buf[256];
        ERR_error_string_n(ERR_get_error(), err_buf, sizeof(err_buf));
        throw std::runtime_error(msg + ": " + err_buf);
    }

public:
    RSAWrapper() : pkey_(nullptr, ::EVP_PKEY_free) {}

    void generate_key() {
        EVP_PKEY_CTX_ptr ctx(EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr), ::EVP_PKEY_CTX_free);
        if (!ctx) handle_openssl_error("Failed to create context");

        if (EVP_PKEY_keygen_init(ctx.get()) <= 0)
            handle_openssl_error("Keygen init failed");
        
        if (EVP_PKEY_CTX_set_rsa_keygen_bits(ctx.get(), key_bits_) <= 0)
            handle_openssl_error("Set key bits failed");

        EVP_PKEY* key = nullptr;
        if (EVP_PKEY_keygen(ctx.get(), &key) <= 0)
            handle_openssl_error("Key generation failed");
        
        pkey_.reset(key);
    }

    std::vector<unsigned char> encrypt(const std::vector<unsigned char>& plaintext) {
        if (!pkey_) throw std::runtime_error("No public key available");
        
        EVP_PKEY_CTX_ptr ctx(EVP_PKEY_CTX_new(pkey_.get(), nullptr), ::EVP_PKEY_CTX_free);
        if (!ctx) handle_openssl_error("Encrypt context creation failed");

        if (EVP_PKEY_encrypt_init(ctx.get()) <= 0)
            handle_openssl_error("Encrypt init failed");
        
        if (EVP_PKEY_CTX_set_rsa_padding(ctx.get(), padding_) <= 0)
            handle_openssl_error("Set padding failed");

        size_t outlen;
        if (EVP_PKEY_encrypt(ctx.get(), nullptr, &outlen, plaintext.data(), plaintext.size()) <= 0)
            handle_openssl_error("Encrypt size check failed");

        std::vector<unsigned char> ciphertext(outlen);
        if (EVP_PKEY_encrypt(ctx.get(), ciphertext.data(), &outlen, 
                           plaintext.data(), plaintext.size()) <= 0) {
            handle_openssl_error("Encryption failed");
        }
        ciphertext.resize(outlen);
        return ciphertext;
    }

    std::vector<unsigned char> decrypt(const std::vector<unsigned char>& ciphertext) {
        if (!pkey_) throw std::runtime_error("No private key available");

        EVP_PKEY_CTX_ptr ctx(EVP_PKEY_CTX_new(pkey_.get(), nullptr), ::EVP_PKEY_CTX_free);
        if (!ctx) handle_openssl_error("Decrypt context creation failed");

        if (EVP_PKEY_decrypt_init(ctx.get()) <= 0)
            handle_openssl_error("Decrypt init failed");
        
        if (EVP_PKEY_CTX_set_rsa_padding(ctx.get(), padding_) <= 0)
            handle_openssl_error("Set padding failed");

        size_t outlen;
        if (EVP_PKEY_decrypt(ctx.get(), nullptr, &outlen, ciphertext.data(), ciphertext.size()) <= 0)
            handle_openssl_error("Decrypt size check failed");

        std::vector<unsigned char> plaintext(outlen);
        if (EVP_PKEY_decrypt(ctx.get(), plaintext.data(), &outlen, 
                           ciphertext.data(), ciphertext.size()) <= 0) {
            handle_openssl_error("Decryption failed");
        }
        plaintext.resize(outlen);
        return plaintext;
    }

    std::string get_public_key_pem() {
        if (!pkey_) throw std::runtime_error("No key available");
        
        BIO_ptr bio(BIO_new(BIO_s_mem()), ::BIO_free);
        if (!bio) handle_openssl_error("BIO creation failed");
        
        if (!PEM_write_bio_PUBKEY(bio.get(), pkey_.get()))
            handle_openssl_error("Public key write failed");
        
        char* data;
        long len = BIO_get_mem_data(bio.get(), &data);
        return std::string(data, len);
    }

    std::string get_private_key_pem() {
        if (!pkey_) throw std::runtime_error("No key available");
        
        BIO_ptr bio(BIO_new(BIO_s_mem()), ::BIO_free);
        if (!bio) handle_openssl_error("BIO creation failed");
        
        if (!PEM_write_bio_PrivateKey(bio.get(), pkey_.get(), nullptr, 
                                    nullptr, 0, nullptr, nullptr))
            handle_openssl_error("Private key write failed");
        
        char* data;
        long len = BIO_get_mem_data(bio.get(), &data);
        return std::string(data, len);
    }

    void load_public_key(const std::string& pem) {
        BIO_ptr bio(BIO_new_mem_buf(pem.data(), pem.size()), ::BIO_free);
        if (!bio) handle_openssl_error("BIO creation failed");
        
        EVP_PKEY* key = PEM_read_bio_PUBKEY(bio.get(), nullptr, nullptr, nullptr);
        if (!key) handle_openssl_error("Public key read failed");
        pkey_.reset(key);
    }

    void load_private_key(const std::string& pem) {
        BIO_ptr bio(BIO_new_mem_buf(pem.data(), pem.size()), ::BIO_free);
        if (!bio) handle_openssl_error("BIO creation failed");
        
        EVP_PKEY* key = PEM_read_bio_PrivateKey(bio.get(), nullptr, nullptr, nullptr);
        if (!key) handle_openssl_error("Private key read failed");
        pkey_.reset(key);
    }
};

int main() {
    try {
        RSAWrapper rsa;
        
        // Generate new key pair
        rsa.generate_key();
        
        // Get keys in PEM format
        std::string pub_key = rsa.get_public_key_pem();
        std::string priv_key = rsa.get_private_key_pem();
        
        // Test encryption/decryption
        std::string original = "Secret message for RSA encryption!";
        std::vector<unsigned char> plaintext(original.begin(), original.end());
        
        auto ciphertext = rsa.encrypt(plaintext);
        auto decrypted = rsa.decrypt(ciphertext);
        
        std::string result(decrypted.begin(), decrypted.end());
        
        std::cout << "Original: " << original << "\n"
                  << "Decrypted: " << result << "\n"
                  << "Match: " << std::boolalpha << (original == result) << "\n";
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}