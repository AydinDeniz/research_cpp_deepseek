#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <random>
#include <openssl/sha.h>

using namespace std;

const string USER_FILE = "users.dat";
const int SALT_LENGTH = 16;

struct UserCredentials {
    string username;
    string salt;
    string password_hash;
};

string sha256(const string &str) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256_CTX sha256;
    SHA256_Init(&sha256);
    SHA256_Update(&sha256, str.c_str(), str.size());
    SHA256_Final(hash, &sha256);
    
    stringstream ss;
    for(int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
        ss << hex << setw(2) << setfill('0') << (int)hash[i];
    }
    return ss.str();
}

string generate_salt() {
    static const char alphanum[] =
        "0123456789"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz";
    
    random_device rd;
    mt19937 gen(rd());
    uniform_int_distribution<> dis(0, sizeof(alphanum) - 2);
    
    string salt;
    salt.reserve(SALT_LENGTH);
    for(int i = 0; i < SALT_LENGTH; ++i) {
        salt += alphanum[dis(gen)];
    }
    return salt;
}

vector<UserCredentials> load_users() {
    vector<UserCredentials> users;
    ifstream file(USER_FILE);
    string line;
    
    while(getline(file, line)) {
        stringstream ss(line);
        UserCredentials uc;
        getline(ss, uc.username, ':');
        getline(ss, uc.salt, ':');
        getline(ss, uc.password_hash);
        users.push_back(uc);
    }
    return users;
}

bool user_exists(const string& username, const vector<UserCredentials>& users) {
    return any_of(users.begin(), users.end(),
        [&](const UserCredentials& uc) { return uc.username == username; });
}

void save_user(const UserCredentials& uc) {
    ofstream file(USER_FILE, ios::app);
    file << uc.username << ":" << uc.salt << ":" << uc.password_hash << "\n";
}

bool register_user() {
    string username, password;
    cout << "Enter username: ";
    getline(cin, username);
    cout << "Enter password: ";
    getline(cin, password);
    
    auto users = load_users();
    if(user_exists(username, users)) {
        cout << "Username already exists!\n";
        return false;
    }
    
    UserCredentials new_user;
    new_user.username = username;
    new_user.salt = generate_salt();
    new_user.password_hash = sha256(password + new_user.salt);
    
    save_user(new_user);
    cout << "Registration successful!\n";
    return true;
}

bool login_user() {
    string username, password;
    cout << "Enter username: ";
    getline(cin, username);
    cout << "Enter password: ";
    getline(cin, password);
    
    auto users = load_users();
    for(const auto& user : users) {
        if(user.username == username) {
            string attempt_hash = sha256(password + user.salt);
            if(attempt_hash == user.password_hash) {
                cout << "Login successful!\n";
                return true;
            }
            cout << "Invalid password!\n";
            return false;
        }
    }
    cout << "User not found!\n";
    return false;
}

int main() {
    while(true) {
        cout << "\n1. Register\n2. Login\n3. Exit\nChoice: ";
        string choice;
        getline(cin, choice);
        
        if(choice == "1") {
            register_user();
        }
        else if(choice == "2") {
            login_user();
        }
        else if(choice == "3") {
            break;
        }
        else {
            cout << "Invalid choice!\n";
        }
    }
    return 0;
}