#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <stack>
#include <memory>
#include <algorithm>
#include <sstream>
#include <map>

using namespace std;

class XMLNode {
public:
    string name;
    map<string, string> attributes;
    vector<shared_ptr<XMLNode>> children;
    weak_ptr<XMLNode> parent;
    string content;

    XMLNode(const string& name) : name(name) {}

    shared_ptr<XMLNode> get_child(const string& name, int index = 0) {
        int count = 0;
        for (auto& child : children) {
            if (child->name == name) {
                if (count == index) return child;
                count++;
            }
        }
        return nullptr;
    }
};

class XMLParser {
private:
    shared_ptr<XMLNode> root;
    stack<shared_ptr<XMLNode>> node_stack;

    string extract_tag_name(const string& tag) {
        size_t end = tag.find_first_of(" \t\n>");
        return tag.substr(0, end);
    }

    void parse_attributes(const string& tag, map<string, string>& attrs) {
        size_t pos = tag.find(' ');
        if (pos == string::npos) return;

        stringstream ss(tag.substr(pos));
        string attr;
        while (ss >> attr) {
            size_t eq = attr.find('=');
            if (eq != string::npos) {
                string key = attr.substr(0, eq);
                string value = attr.substr(eq+1);
                if (value.front() == '"' && value.back() == '"') {
                    value = value.substr(1, value.size()-2);
                }
                attrs[key] = value;
            }
        }
    }

public:
    shared_ptr<XMLNode> parse(const string& filename) {
        ifstream file(filename);
        if (!file.is_open()) throw runtime_error("Could not open file");

        string line;
        while (getline(file, line)) {
            line.erase(remove(line.begin(), line.end(), '\r'), line.end());
            line.erase(remove(line.begin(), line.end(), '\t'), line.end());
            size_t pos = 0;

            while (pos < line.size()) {
                if (line[pos] == '<') {
                    size_t end = line.find('>', pos);
                    if (end == string::npos) break;

                    string tag = line.substr(pos+1, end-pos-1);
                    pos = end + 1;

                    if (tag[0] == '/') { // Closing tag
                        if (!node_stack.empty()) {
                            node_stack.pop();
                        }
                    } else { // Opening tag
                        string name = extract_tag_name(tag);
                        auto node = make_shared<XMLNode>(name);
                        parse_attributes(tag, node->attributes);

                        if (!node_stack.empty()) {
                            node->parent = node_stack.top();
                            node_stack.top()->children.push_back(node);
                        } else {
                            root = node;
                        }
                        node_stack.push(node);
                    }
                } else { // Text content
                    size_t end = line.find('<', pos);
                    if (end == string::npos) end = line.size();
                    string content = line.substr(pos, end-pos);
                    pos = end;

                    if (!content.empty() && !node_stack.empty()) {
                        node_stack.top()->content = content;
                    }
                }
            }
        }
        return root;
    }

    shared_ptr<XMLNode> query(shared_ptr<XMLNode> start, const string& path) {
        auto current = start;
        vector<string> parts;
        stringstream ss(path);
        string part;

        while (getline(ss, part, '/')) {
            if (!part.empty()) parts.push_back(part);
        }

        for (auto& part : parts) {
            size_t pos = part.find('[');
            if (pos != string::npos) {
                string name = part.substr(0, pos);
                string index_part = part.substr(pos+1, part.find(']')-pos-1);
                int index = stoi(index_part) - 1; // Convert to 0-based index

                current = current->get_child(name, index);
            } else if (part[0] == '@') {
                string attr = part.substr(1);
                cout << "Attribute value: " << current->attributes[attr] << endl;
                return nullptr;
            } else {
                current = current->get_child(part);
            }

            if (!current) break;
        }
        return current;
    }
};

int main() {
    XMLParser parser;
    try {
        auto root = parser.parse("books.xml");
        auto result = parser.query(root, "bookstore/book[1]/title");

        if (result) {
            cout << "Found node: " << result->name << endl;
            cout << "Attributes: " << endl;
            for (auto& [key, val] : result->attributes) {
                cout << "  " << key << " = " << val << endl;
            }
        }
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
    }
    return 0;
}