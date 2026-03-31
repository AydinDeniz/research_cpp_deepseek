#include <algorithm>
#include <stdexcept>

template <typename T>
class DynamicArray {
    T* data;
    size_t capacity;
    size_t current_size;

    void resize() {
        capacity = capacity ? capacity * 2 : 1;
        T* new_data = new T[capacity];
        std::copy(data, data + current_size, new_data);
        delete[] data;
        data = new_data;
    }

public:
    // Constructors
    DynamicArray() : data(new T[2]), capacity(2), current_size(0) {}
    
    explicit DynamicArray(size_t initial_capacity) :
        data(new T[initial_capacity]), capacity(initial_capacity), current_size(0) {}

    // Rule of Five
    ~DynamicArray() { delete[] data; }
    
    DynamicArray(const DynamicArray& other) :
        data(new T[other.capacity]),
        capacity(other.capacity),
        current_size(other.current_size) {
        std::copy(other.data, other.data + current_size, data);
    }

    DynamicArray& operator=(const DynamicArray& other) {
        if (this != &other) {
            DynamicArray temp(other);
            swap(*this, temp);
        }
        return *this;
    }

    DynamicArray(DynamicArray&& other) noexcept :
        data(other.data),
        capacity(other.capacity),
        current_size(other.current_size) {
        other.data = nullptr;
        other.capacity = 0;
        other.current_size = 0;
    }

    DynamicArray& operator=(DynamicArray&& other) noexcept {
        swap(*this, other);
        return *this;
    }

    friend void swap(DynamicArray& first, DynamicArray& second) noexcept {
        using std::swap;
        swap(first.data, second.data);
        swap(first.capacity, second.capacity);
        swap(first.current_size, second.current_size);
    }

    // Element access
    T& operator[](size_t index) { return data[index]; }
    const T& operator[](size_t index) const { return data[index]; }

    T& at(size_t index) {
        if (index >= current_size) throw std::out_of_range("Index out of range");
        return data[index];
    }

    // Capacity
    size_t size() const { return current_size; }
    size_t get_capacity() const { return capacity; }
    bool empty() const { return current_size == 0; }

    // Modifiers
    void push_back(const T& value) {
        if (current_size == capacity) resize();
        data[current_size++] = value;
    }

    void pop_back() {
        if (current_size > 0) --current_size;
    }

    // Iterators
    T* begin() { return data; }
    const T* begin() const { return data; }
    T* end() { return data + current_size; }
    const T* end() const { return data + current_size; }
};

// Example usage:
#include <iostream>

int main() {
    DynamicArray<int> arr;
    arr.push_back(1);
    arr.push_back(2);
    arr.push_back(3);
    
    std::cout << "Size: " << arr.size() 
              << ", Capacity: " << arr.get_capacity() << "\n";
    
    arr.pop_back();
    std::cout << "Elements: ";
    for (const auto& num : arr) {
        std::cout << num << " ";
    }
}