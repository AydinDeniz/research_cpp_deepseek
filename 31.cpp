#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>

using namespace std;

const string USER_FILE = "users.dat";

struct User {
    string username;
    string password_hash;
};

// Simple XOR-based "hashing" for demonstration purposes
string simple_hash(const string& input) {
    const char key = 0xAA;
    string output = input;
    for (char& c : output) {
        c ^= key;
    }
    return output;
}

vector<User> load_users() {
    vector<User> users;
    ifstream file(USER_FILE);
    string line;
    
    while (getline(file, line)) {
        size_t delimiter = line.find('|');
        if (delimiter != string::npos) {
            users.push_back({
                line.substr(0, delimiter),
                line.substr(delimiter + 1)
            });
        }
    }
    return users;
}

bool save_users(const vector<User>& users) {
    ofstream file(USER_FILE);
    if (!file.is_open()) return false;
    
    for (const auto& user : users) {
        file << user.username << "|" << user.password_hash << "\n";
    }
    return true;
}

bool register_user() {
    vector<User> users = load_users();
    User new_user;
    
    cout << "Enter username: ";
    getline(cin, new_user.username);
    
    // Check if username exists
    if (any_of(users.begin(), users.end(), 
              [&](const User& u) { return u.username == new_user.username; })) {
        cout << "Username already exists!\n";
        return false;
    }
    
    cout << "Enter password: ";
    string password;
    getline(cin, password);
    new_user.password_hash = simple_hash(password);
    
    users.push_back(new_user);
    return save_users(users);
}

bool login() {
    vector<User> users = load_users();
    string username, password;
    
    cout << "Username: ";
    getline(cin, username);
    cout << "Password: ";
    getline(cin, password);
    
    string hashed_pw = simple_hash(password);
    
    for (const auto& user : users) {
        if (user.username == username && user.password_hash == hashed_pw) {
            return true;
        }
    }
    return false;
}

int main() {
    while (true) {
        cout << "\n1. Register\n2. Login\n3. Exit\nChoice: ";
        string choice;
        getline(cin, choice);
        
        if (choice == "1") {
            if (register_user()) {
                cout << "Registration successful!\n";
            } else {
                cout << "Registration failed!\n";
            }
        } else if (choice == "2") {
            if (login()) {
                cout << "Login successful!\n";
            } else {
                cout << "Invalid credentials!\n";
            }
        } else if (choice == "3") {
            break;
        } else {
            cout << "Invalid choice!\n";
        }
    }
    return 0;
}