#include <fstream>
#include <sstream>
#include <queue>
#include <string>

using namespace std;

struct TreeNode {
    int val;
    TreeNode *left;
    TreeNode *right;
    TreeNode(int x) : val(x), left(nullptr), right(nullptr) {}
};

class Codec {
public:
    // Serialization
    void serialize(TreeNode* root, const string& filename) {
        ofstream out(filename);
        serializeHelper(root, out);
        out.close();
    }

    // Deserialization
    TreeNode* deserialize(const string& filename) {
        ifstream in(filename);
        string data;
        getline(in, data);
        in.close();
        
        queue<string> nodes;
        stringstream ss(data);
        string token;
        while (ss >> token) {
            nodes.push(token);
        }
        
        return deserializeHelper(nodes);
    }

private:
    void serializeHelper(TreeNode* node, ostream& out) {
        if (!node) {
            out << "N ";
            return;
        }
        out << node->val << " ";
        serializeHelper(node->left, out);
        serializeHelper(node->right, out);
    }

    TreeNode* deserializeHelper(queue<string>& nodes) {
        if (nodes.empty()) return nullptr;
        
        string val = nodes.front();
        nodes.pop();
        
        if (val == "N") return nullptr;
        
        TreeNode* node = new TreeNode(stoi(val));
        node->left = deserializeHelper(nodes);
        node->right = deserializeHelper(nodes);
        return node;
    }
};