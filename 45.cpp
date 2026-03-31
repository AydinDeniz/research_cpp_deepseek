#include <iostream>
#include <string>
#include <chrono>
#include <mutex>
#include <cstdlib>
#include <stdexcept>

using namespace std;
using namespace chrono;

class APITokenManager {
private:
    string api_key;
    string current_token;
    system_clock::time_point expiration;
    mutex token_mutex;
    
    // Default token expiration (1 hour)
    static const minutes DEFAULT_EXPIRATION;

    void load_initial_credentials() {
        const char* env_key = getenv("API_KEY");
        const char* env_token = getenv("INITIAL_TOKEN");
        
        if (!env_key || !env_token) {
            throw runtime_error("Missing API credentials in environment");
        }
        
        api_key = env_key;
        current_token = env_token;
        expiration = system_clock::now() + DEFAULT_EXPIRATION;
    }

    void refresh_token() {
        // Replace with actual API refresh logic
        cout << "Refreshing token...\n";
        
        // Simulated API call
        current_token = "new_token_" + to_string(rand() % 1000);
        expiration = system_clock::now() + DEFAULT_EXPIRATION;
    }

public:
    APITokenManager() {
        load_initial_credentials();
    }

    string get_token() {
        lock_guard<mutex> lock(token_mutex);
        
        if (system_clock::now() >= expiration) {
            refresh_token();
        }
        
        return current_token;
    }

    // Add these for extension
    void update_credentials(const string& new_key, const string& new_token, 
                          const seconds& validity) {
        lock_guard<mutex> lock(token_mutex);
        api_key = new_key;
        current_token = new_token;
        expiration = system_clock::now() + validity;
    }

    static bool validate_token(const string& token) {
        return !token.empty() && token.length() >= 8;
    }
};

const minutes APITokenManager::DEFAULT_EXPIRATION = 60min;

// Example usage
int main() {
    try {
        APITokenManager manager;
        
        cout << "Initial token: " << manager.get_token() << endl;
        cout << "Next token: " << manager.get_token() << endl;
    }
    catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }
    
    return 0;
}