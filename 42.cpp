#include <iostream>
#include <fstream>
#include <vector>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

using namespace std;

const int KEY_LENGTH = 32; // AES-256
const int IV_LENGTH = 16;
const int SALT_LENGTH = 16;
const int PBKDF2_ITERATIONS = 100000;

void handle_openssl_error() {
    ERR_print_errors_fp(stderr);
    exit(EXIT_FAILURE);
}

void derive_key(const string& password, const unsigned char* salt, 
                unsigned char* key, unsigned char* iv) {
    if (PKCS5_PBKDF2_HMAC(password.c_str(), password.length(),
                         salt, SALT_LENGTH,
                         PBKDF2_ITERATIONS,
                         EVP_sha256(),
                         KEY_LENGTH + IV_LENGTH, key) != 1) {
        handle_openssl_error();
    }
}

void encrypt_file(const string& input_path, const string& output_path,
                 const string& password) {
    ifstream in(input_path, ios::binary);
    ofstream out(output_path, ios::binary);
    
    // Generate random salt
    unsigned char salt[SALT_LENGTH];
    if (RAND_bytes(salt, SALT_LENGTH) != 1) handle_openssl_error();
    out.write(reinterpret_cast<char*>(salt), SALT_LENGTH);

    // Derive key and IV
    unsigned char key[KEY_LENGTH + IV_LENGTH];
    derive_key(password, salt, key, key + KEY_LENGTH);

    // Initialize encryption context
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, key, key + KEY_LENGTH) != 1)
        handle_openssl_error();

    // Write IV to file
    out.write(reinterpret_cast<char*>(key + KEY_LENGTH), IV_LENGTH);

    // Encrypt data
    vector<unsigned char> in_buf(4096), out_buf(4096 + EVP_MAX_BLOCK_LENGTH);
    int bytes_read, out_len;
    
    while ((bytes_read = in.read(reinterpret_cast<char*>(in_buf.data()), 
                                in_buf.size()).gcount()) > 0) {
        if (EVP_EncryptUpdate(ctx, out_buf.data(), &out_len, 
                            in_buf.data(), bytes_read) != 1)
            handle_openssl_error();
        out.write(reinterpret_cast<char*>(out_buf.data()), out_len);
    }

    // Finalize encryption
    if (EVP_EncryptFinal_ex(ctx, out_buf.data(), &out_len) != 1)
        handle_openssl_error();
    out.write(reinterpret_cast<char*>(out_buf.data()), out_len);

    EVP_CIPHER_CTX_free(ctx);
}

void decrypt_file(const string& input_path, const string& output_path,
                 const string& password) {
    ifstream in(input_path, ios::binary);
    ofstream out(output_path, ios::binary);

    // Read salt
    unsigned char salt[SALT_LENGTH];
    in.read(reinterpret_cast<char*>(salt), SALT_LENGTH);

    // Derive key and IV
    unsigned char key[KEY_LENGTH + IV_LENGTH];
    derive_key(password, salt, key, key + KEY_LENGTH);

    // Read IV from file
    unsigned char iv[IV_LENGTH];
    in.read(reinterpret_cast<char*>(iv), IV_LENGTH);

    // Initialize decryption context
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, key, iv) != 1)
        handle_openssl_error();

    // Decrypt data
    vector<unsigned char> in_buf(4096 + EVP_MAX_BLOCK_LENGTH), out_buf(4096);
    int bytes_read, out_len;
    
    while ((bytes_read = in.read(reinterpret_cast<char*>(in_buf.data()), 
                                in_buf.size()).gcount()) > 0) {
        if (EVP_DecryptUpdate(ctx, out_buf.data(), &out_len, 
                            in_buf.data(), bytes_read) != 1)
            handle_openssl_error();
        out.write(reinterpret_cast<char*>(out_buf.data()), out_len);
    }

    // Finalize decryption
    if (EVP_DecryptFinal_ex(ctx, out_buf.data(), &out_len) != 1) {
        cerr << "Decryption failed - wrong password?\n";
        exit(EXIT_FAILURE);
    }
    out.write(reinterpret_cast<char*>(out_buf.data()), out_len);

    EVP_CIPHER_CTX_free(ctx);
}

int main(int argc, char* argv[]) {
    if (argc != 5) {
        cerr << "Usage: " << argv[0] << " <encrypt|decrypt> <input> <output> <password>\n";
        return EXIT_FAILURE;
    }

    OpenSSL_add_all_algorithms();
    string mode(argv[1]), input(argv[2]), output(argv[3]), password(argv[4]);

    try {
        if (mode == "encrypt") {
            encrypt_file(input, output, password);
            cout << "Encryption successful\n";
        }
        else if (mode == "decrypt") {
            decrypt_file(input, output, password);
            cout << "Decryption successful\n";
        }
        else {
            cerr << "Invalid mode\n";
            return EXIT_FAILURE;
        }
    }
    catch (const exception& e) {
        cerr << "Error: " << e.what() << "\n";
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}