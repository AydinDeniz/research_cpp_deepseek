#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <vector>
#include <cctype>
#include <stdexcept>
#include <sstream>

class JSONValue {
public:
    enum Type { Null, Boolean, Number, String, Object, Array };
    Type type;
    
    // Union would be more memory efficient but complicates string handling
    bool booleanValue;
    double numberValue;
    std::string stringValue;
    std::map<std::string, JSONValue> objectValue;
    std::vector<JSONValue> arrayValue;

    JSONValue() : type(Null) {}
    JSONValue(bool b) : type(Boolean), booleanValue(b) {}
    JSONValue(double n) : type(Number), numberValue(n) {}
    JSONValue(const std::string& s) : type(String), stringValue(s) {}
    JSONValue(const std::map<std::string, JSONValue>& o) : type(Object), objectValue(o) {}
    JSONValue(const std::vector<JSONValue>& a) : type(Array), arrayValue(a) {}

    const JSONValue& operator[](const std::string& key) const {
        if (type != Object) throw std::runtime_error("Not an object");
        return objectValue.at(key);
    }

    const JSONValue& operator[](size_t index) const {
        if (type != Array) throw std::runtime_error("Not an array");
        return arrayValue.at(index);
    }
};

class JSONParser {
public:
    JSONParser(const std::string& input) : data(input), pos(0) {}

    JSONValue parse() {
        skipWhitespace();
        char c = peekChar();
        if (c == '{') return parseObject();
        if (c == '[') return parseArray();
        throw std::runtime_error("Invalid JSON structure");
    }

private:
    std::string data;
    size_t pos;

    char peekChar() const {
        if (pos >= data.size()) return '\0';
        return data[pos];
    }

    char nextChar() {
        if (pos >= data.size()) return '\0';
        return data[pos++];
    }

    void skipWhitespace() {
        while (pos < data.size() && std::isspace(peekChar())) pos++;
    }

    JSONValue parseValue() {
        skipWhitespace();
        char c = peekChar();
        switch (c) {
            case '{': return parseObject();
            case '[': return parseArray();
            case '"': return parseString();
            case 't': return parseTrue();
            case 'f': return parseFalse();
            case 'n': return parseNull();
            default:
                if (c == '-' || std::isdigit(c)) return parseNumber();
                throw std::runtime_error("Unexpected character");
        }
    }

    JSONValue parseObject() {
        std::map<std::string, JSONValue> obj;
        expect('{');
        while (true) {
            skipWhitespace();
            if (peekChar() == '}') {
                nextChar();
                break;
            }
            std::string key = parseString().stringValue;
            skipWhitespace();
            expect(':');
            JSONValue value = parseValue();
            obj[key] = value;
            skipWhitespace();
            if (peekChar() == ',') nextChar();
        }
        return JSONValue(obj);
    }

    JSONValue parseArray() {
        std::vector<JSONValue> arr;
        expect('[');
        while (true) {
            skipWhitespace();
            if (peekChar() == ']') {
                nextChar();
                break;
            }
            arr.push_back(parseValue());
            skipWhitespace();
            if (peekChar() == ',') nextChar();
        }
        return JSONValue(arr);
    }

    JSONValue parseString() {
        expect('"');
        std::string value;
        while (true) {
            char c = nextChar();
            if (c == '"') break;
            if (c == '\\') {
                c = nextChar();
                switch (c) {
                    case '"': value += '"'; break;
                    case '\\': value += '\\'; break;
                    case '/': value += '/'; break;
                    case 'b': value += '\b'; break;
                    case 'f': value += '\f'; break;
                    case 'n': value += '\n'; break;
                    case 'r': value += '\r'; break;
                    case 't': value += '\t'; break;
                    default: throw std::runtime_error("Invalid escape sequence");
                }
            } else {
                value += c;
            }
        }
        return JSONValue(value);
    }

    JSONValue parseNumber() {
        std::string numStr;
        if (peekChar() == '-') numStr += nextChar();
        while (std::isdigit(peekChar())) numStr += nextChar();
        if (peekChar() == '.') {
            numStr += nextChar();
            while (std::isdigit(peekChar())) numStr += nextChar();
        }
        if (peekChar() == 'e' || peekChar() == 'E') {
            numStr += nextChar();
            if (peekChar() == '+' || peekChar() == '-') numStr += nextChar();
            while (std::isdigit(peekChar())) numStr += nextChar();
        }
        try {
            return JSONValue(std::stod(numStr));
        } catch (...) {
            throw std::runtime_error("Invalid number format");
        }
    }

    JSONValue parseTrue() {
        expect("true");
        return JSONValue(true);
    }

    JSONValue parseFalse() {
        expect("false");
        return JSONValue(false);
    }

    JSONValue parseNull() {
        expect("null");
        return JSONValue();
    }

    void expect(char expected) {
        char c = nextChar();
        if (c != expected) {
            std::string msg = "Expected '";
            msg += expected;
            msg += "' but got '";
            msg += c;
            msg += "'";
            throw std::runtime_error(msg);
        }
    }

    void expect(const std::string& expected) {
        for (char e : expected) {
            if (nextChar() != e) {
                throw std::runtime_error("Unexpected literal");
            }
        }
    }
};

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <file.json>\n";
        return 1;
    }

    try {
        std::ifstream file(argv[1]);
        std::string content((std::istreambuf_iterator<char>(file)), 
                           std::istreambuf_iterator<char>());

        JSONParser parser(content);
        JSONValue root = parser.parse();

        // Example: Access nested values
        if (root.type == JSONValue::Object) {
            const JSONValue& person = root["person"];
            if (person.type == JSONValue::Object) {
                std::cout << "Name: " << person["name"].stringValue << "\n";
                std::cout << "Age: " << person["age"].numberValue << "\n";
            }
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}