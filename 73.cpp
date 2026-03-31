#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <stack>
#include <sstream>
#include <cctype>

class XmlNode {
public:
    std::string name;
    std::string value;
    std::map<std::string, std::string> attributes;
    std::vector<std::shared_ptr<XmlNode>> children;
    XmlNode* parent = nullptr;

    XmlNode(const std::string& name, XmlNode* parent = nullptr) 
        : name(name), parent(parent) {}

    std::vector<XmlNode*> find(const std::string& path) {
        std::vector<XmlNode*> results;
        std::istringstream iss(path);
        std::string token;
        std::vector<std::string> parts;
        
        while (getline(iss, token, '/')) {
            if (!token.empty()) parts.push_back(token);
        }
        
        findHelper(parts, 0, results);
        return results;
    }

private:
    void findHelper(const std::vector<std::string>& parts, size_t index, 
                   std::vector<XmlNode*>& results) {
        if (index >= parts.size()) {
            results.push_back(this);
            return;
        }

        for (auto& child : children) {
            if (child->name == parts[index]) {
                child->findHelper(parts, index + 1, results);
            }
        }
    }
};

class XmlParser {
public:
    std::unique_ptr<XmlNode> parse(const std::string& xml) {
        std::stack<std::unique_ptr<XmlNode>> node_stack;
        std::unique_ptr<XmlNode> root;
        size_t pos = 0;

        while (pos < xml.size()) {
            if (xml[pos] == '<') {
                bool is_closing = (xml[pos+1] == '/');
                size_t tag_start = pos + 1 + (is_closing ? 1 : 0);
                size_t tag_end = xml.find('>', tag_start);
                std::string tag = xml.substr(tag_start, tag_end - tag_start);

                if (!is_closing) {
                    size_t space_pos = tag.find(' ');
                    std::string name = tag.substr(0, space_pos);
                    
                    auto node = std::make_unique<XmlNode>(name);
                    if (node_stack.empty()) {
                        root = std::move(node);
                        node_stack.push(std::move(root));
                    } else {
                        node->parent = node_stack.top().get();
                        node_stack.top()->children.push_back(std::move(node));
                        node_stack.push(std::move(node_stack.top()->children.back()));
                    }

                    // Parse attributes
                    if (space_pos != std::string::npos) {
                        std::string attr_str = tag.substr(space_pos + 1);
                        parseAttributes(attr_str, node_stack.top()->attributes);
                    }
                } else {
                    node_stack.pop();
                }
                pos = tag_end + 1;
            } else {
                size_t text_end = xml.find('<', pos);
                std::string text = xml.substr(pos, text_end - pos);
                text = trim(text);
                if (!text.empty()) {
                    node_stack.top()->value = text;
                }
                pos = text_end;
            }
        }
        return std::move(root);
    }

private:
    static std::string trim(const std::string& s) {
        size_t first = s.find_first_not_of(" \t\n\r");
        size_t last = s.find_last_not_of(" \t\n\r");
        if (first == std::string::npos) return "";
        return s.substr(first, (last - first + 1));
    }

    static void parseAttributes(const std::string& str, 
                               std::map<std::string, std::string>& attrs) {
        size_t pos = 0;
        while (pos < str.size()) {
            size_t eq_pos = str.find('=', pos);
            if (eq_pos == std::string::npos) break;
            
            std::string key = trim(str.substr(pos, eq_pos - pos));
            pos = eq_pos + 1;
            
            char quote = str[pos];
            pos++;
            size_t end_quote = str.find(quote, pos);
            std::string value = str.substr(pos, end_quote - pos);
            attrs[key] = value;
            pos = end_quote + 1;
        }
    }
};

// Example usage:
// <root>
//   <books>
//     <book id="1">
//       <title>Modern C++</title>
//       <author>John Doe</author>
//     </book>
//   </books>
// </root>

int main() {
    std::string xml = R"(
        <root>
            <books>
                <book id="101">
                    <title>Modern C++</title>
                    <author>John Doe</author>
                </book>
                <book id="102">
                    <title>XML Parsing</title>
                    <author>Jane Smith</author>
                </book>
            </books>
        </root>
    )";

    XmlParser parser;
    auto root = parser.parse(xml);
    
    // Find all book titles
    auto results = root->find("root/books/book/title");
    for (auto node : results) {
        std::cout << "Book Title: " << node->value << "\n";
    }

    // Find book with ID 102
    auto book102 = root->find("root/books/book[@id='102']");
    if (!book102.empty()) {
        std::cout << "Book 102 Author: " 
                  << book102[0]->find("author")[0]->value << "\n";
    }
}