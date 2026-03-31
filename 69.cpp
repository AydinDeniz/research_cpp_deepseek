#include <fstream>
#include <vector>
#include <string>
#include <system_error>
#include <cerrno>
#include <cstring>

using namespace std;

bool copy_file(const string& source_path, const string& dest_path, string& error_msg) {
    // Check for self-copy
    if (source_path == dest_path) {
        error_msg = "Source and destination paths are identical";
        return false;
    }

    // Open source file
    ifstream source(source_path, ios::binary);
    if (!source) {
        error_msg = "Failed to open source file: " + string(strerror(errno));
        return false;
    }

    // Open destination file
    ofstream dest(dest_path, ios::binary | ios::trunc);
    if (!dest) {
        error_msg = "Failed to open destination file: " + string(strerror(errno));
        return false;
    }

    // Copy contents in 1MB chunks
    vector<char> buffer(1024 * 1024); 
    streamsize bytes_read;
    
    while (source.read(buffer.data(), buffer.size()) || 
          (source.eof() && (bytes_read = source.gcount()) > 0)) {
        // Write chunk to destination
        dest.write(buffer.data(), source.gcount());
        if (!dest) {
            error_msg = "Write error during copy: " + string(strerror(errno));
            return false;
        }
        
        // Handle partial read before EOF
        if (source.eof()) break;
    }

    // Check for read errors
    if (!source.eof() && source.fail()) {
        error_msg = "Read error during copy: " + string(strerror(errno));
        return false;
    }

    // Ensure all data is flushed to disk
    dest.flush();
    if (!dest) {
        error_msg = "Flush error after copy: " + string(strerror(errno));
        return false;
    }

    return true;
}