#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include <cctype>

using namespace std;

bool save_clean_input(const string& filename) {
    string input;
    
    // Get user input
    cout << "Enter your text: ";
    getline(cin, input);

    // Trim whitespace from both ends
    auto start = input.find_first_not_of(" \t\n\r");
    auto end = input.find_last_not_of(" \t\n\r");
    string cleaned = (start != string::npos) ? 
        input.substr(start, (end - start) + 1) : "";

    // Remove non-alphanumeric characters
    cleaned.erase(remove_if(cleaned.begin(), cleaned.end(),
        [](char c) { return !isalnum(static_cast<unsigned char>(c)); }),
        cleaned.end());

    // Save to file
    ofstream outfile(filename);
    if (!outfile) {
        cerr << "Error: Could not open file for writing" << endl;
        return false;
    }
    
    outfile << cleaned;
    outfile.close();
    
    return true;
}
// Add UTF-8 support (requires ICU or similar library)
#include <unicode/unistr.h>
void clean_utf8(string& str) {
    icu::UnicodeString ustr = icu::UnicodeString::fromUTF8(str);
    // perform Unicode-aware cleaning
}
// Add input validation loop
do {
    cout << "Enter text (or 'quit' to exit): ";
    getline(cin, input);
    if (input == "quit") break;
    // processing...
} while (true);
// Add allowed special characters
const string ALLOWED_SPECIAL = "_-";
[](char c) { 
    return !isalnum(static_cast<unsigned char>(c)) && 
           ALLOWED_SPECIAL.find(c) == string::npos; 
}
int main() {
    if (save_clean_input("clean_output.txt")) {
        cout << "Successfully saved cleaned text!" << endl;
    } else {
        cout << "Failed to save text." << endl;
    }
    return 0;
}