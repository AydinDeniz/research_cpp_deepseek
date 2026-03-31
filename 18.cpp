#include <iostream>
#include <stdexcept>

template <typename T>
class BST {
private:
    struct Node {
        T data;
        Node* left;
        Node* right;
        Node(const T& val) : data(val), left(nullptr), right(nullptr) {}
    };

    Node* root;

    // Helper functions
    Node*& findMin(Node*& node) {
        return (node->left) ? findMin(node->left) : node;
    }

    bool insert(Node*& node, const T& value) {
        if (!node) {
            node = new Node(value);
            return true;
        }
        if (value < node->data) return insert(node->left, value);
        if (value > node->data) return insert(node->right, value);
        return false; // Duplicate
    }

    bool remove(Node*& node, const T& value) {
        if (!node) return false;
        
        if (value < node->data) return remove(node->left, value);
        if (value > node->data) return remove(node->right, value);

        // Node found
        if (!node->left && !node->right) { // No children
            delete node;
            node = nullptr;
        }
        else if (!node->left) { // Only right child
            Node* temp = node;
            node = node->right;
            delete temp;
        }
        else if (!node->right) { // Only left child
            Node* temp = node;
            node = node->left;
            delete temp;
        }
        else { // Two children
            Node*& successor = findMin(node->right);
            node->data = successor->data;
            Node* temp = successor;
            successor = successor->right;
            delete temp;
        }
        return true;
    }

    bool search(Node* node, const T& value) const {
        if (!node) return false;
        if (value < node->data) return search(node->left, value);
        if (value > node->data) return search(node->right, value);
        return true;
    }

    void clear(Node* node) {
        if (node) {
            clear(node->left);
            clear(node->right);
            delete node;
        }
    }

public:
    BST() : root(nullptr) {}
    ~BST() { clear(root); }

    // Public interface
    bool insert(const T& value) { return insert(root, value); }
    bool remove(const T& value) { return remove(root, value); }
    bool contains(const T& value) const { return search(root, value); }

    // Utility functions
    void printInOrder(Node* node) const {
        if (node) {
            printInOrder(node->left);
            std::cout << node->data << " ";
            printInOrder(node->right);
        }
    }

    void display() const {
        printInOrder(root);
        std::cout << "\n";
    }
};

int main() {
    BST<int> tree;
    
    // Insert test values
    tree.insert(50);
    tree.insert(30);
    tree.insert(70);
    tree.insert(20);
    tree.insert(40);
    tree.insert(60);
    tree.insert(80);

    std::cout << "Initial tree: ";
    tree.display();

    // Search test
    std::cout << "Contains 40: " << (tree.contains(40) ? "Yes" : "No") << "\n";
    std::cout << "Contains 45: " << (tree.contains(45) ? "Yes" : "No") << "\n";

    // Delete tests
    tree.remove(20); // Leaf node
    std::cout << "After deleting 20: ";
    tree.display();

    tree.remove(30); // Node with one child
    std::cout << "After deleting 30: ";
    tree.display();

    tree.remove(50); // Node with two children
    std::cout << "After deleting 50: ";
    tree.display();

    return 0;
}