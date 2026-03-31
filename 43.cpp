#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <sstream>

using namespace std;

class FormParser {
private:
    map<string, string> fields;
    string boundary;

    string url_decode(const string& str) {
        string result;
        char ch;
        for (size_t i = 0; i < str.length(); i++) {
            if (str[i] == '+') {
                result += ' ';
            } else if (str[i] == '%' && i+2 < str.length()) {
                int hex = stoi(str.substr(i+1, 2), nullptr, 16);
                result += static_cast<char>(hex);
                i += 2;
            } else {
                result += str[i];
            }
        }
        return result;
    }

    vector<string> split_string(const string& s, const string& delimiter) {
        vector<string> tokens;
        size_t pos = 0, last = 0;
        while ((pos = s.find(delimiter, last)) != string::npos) {
            tokens.push_back(s.substr(last, pos - last));
            last = pos + delimiter.length();
        }
        tokens.push_back(s.substr(last));
        return tokens;
    }

    string trim(const string& s) {
        auto start = s.begin();
        while (start != s.end() && isspace(*start)) start++;
        auto end = s.end();
        do { end--; } while (distance(start, end) > 0 && isspace(*end));
        return string(start, end + 1);
    }

    void parse_urlencoded(const string& body) {
        vector<string> pairs = split_string(body, "&");
        for (const string& pair : pairs) {
            vector<string> kv = split_string(pair, "=");
            if (kv.size() == 2) {
                string key = url_decode(kv[0]);
                string value = url_decode(kv[1]);
                fields[key] = value;
            }
        }
    }

    void parse_multipart(const string& body) {
        string delimiter = "--" + boundary;
        vector<string> parts = split_string(body, delimiter);
        
        for (const string& part : parts) {
            if (part.empty() || part == "--") continue;
            
            size_t header_end = part.find("\r\n\r\n");
            if (header_end == string::npos) continue;
            
            string headers = part.substr(0, header_end);
            string content = part.substr(header_end + 4);
            content = content.substr(0, content.find("\r\n--"));

            size_t name_pos = headers.find("name=\"");
            if (name_pos == string::npos) continue;
            
            name_pos += 6;
            size_t name_end = headers.find("\"", name_pos);
            string name = headers.substr(name_pos, name_end - name_pos);
            
            fields[name] = trim(content);
        }
    }

public:
    explicit FormParser(const string& content_type) {
        size_t boundary_pos = content_type.find("boundary=");
        if (boundary_pos != string::npos) {
            boundary = content_type.substr(boundary_pos + 9);
        }
    }

    void parse(const string& body, const string& content_type) {
        fields.clear();
        if (content_type.find("application/x-www-form-urlencoded") != string::npos) {
            parse_urlencoded(body);
        } else if (content_type.find("multipart/form-data") != string::npos) {
            parse_multipart(body);
        }
    }

    const map<string, string>& get_fields() const {
        return fields;
    }
};
struct FormFile {
    string filename;
    string content_type;
    vector<uint8_t> data;
};

map<string, FormFile> file_fields;

// Add support for file content parsing:
void handle_file_upload(const string& headers, const string& content) {
    // Parse filename and content-type from headers
    // Store binary data in FormFile structure
}
int main() {
    // Example usage
    string content_type = "multipart/form-data; boundary=----WebKitFormBoundaryABC123";
    string post_body = 
        "------WebKitFormBoundaryABC123\r\n"
        "Content-Disposition: form-data; name=\"username\"\r\n\r\n"
        "john_doe\r\n"
        "------WebKitFormBoundaryABC123\r\n"
        "Content-Disposition: form-data; name=\"email\"\r\n\r\n"
        "john@example.com\r\n"
        "------WebKitFormBoundaryABC123--\r\n";

    FormParser parser(content_type);
    parser.parse(post_body, content_type);

    cout << "Parsed form fields:\n";
    for (const auto& pair : parser.get_fields()) {
        cout << pair.first << " = " << pair.second << endl;
    }

    return 0;
}