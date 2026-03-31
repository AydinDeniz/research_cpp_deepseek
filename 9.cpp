#include <iostream>

struct Node {
    int data;
    Node* next;
    Node(int val) : data(val), next(nullptr) {}
};

Node* mergeSortedLists(Node* l1, Node* l2) {
    Node dummy(0);          // Dummy node to simplify edge cases
    Node* tail = &dummy;    // Tail pointer for building new list

    while (l1 && l2) {
        if (l1->data <= l2->data) {
            tail->next = l1;
            l1 = l1->next;
        } else {
            tail->next = l2;
            l2 = l2->next;
        }
        tail = tail->next;
    }

    // Attach remaining elements from either list
    tail->next = l1 ? l1 : l2;

    return dummy.next;
}

// Helper function to print linked list
void printList(Node* head) {
    while (head) {
        std::cout << head->data << " ";
        head = head->next;
    }
    std::cout << std::endl;
}

// Helper function to delete list
void deleteList(Node* head) {
    while (head) {
        Node* temp = head;
        head = head->next;
        delete temp;
    }
}

int main() {
    // Create first sorted list: 1->3->5
    Node* list1 = new Node(1);
    list1->next = new Node(3);
    list1->next->next = new Node(5);

    // Create second sorted list: 2->4->6
    Node* list2 = new Node(2);
    list2->next = new Node(4);
    list2->next->next = new Node(6);

    std::cout << "List 1: ";
    printList(list1);
    std::cout << "List 2: ";
    printList(list2);

    Node* merged = mergeSortedLists(list1, list2);
    std::cout << "Merged list: ";
    printList(merged);

    deleteList(merged);
    return 0;
}