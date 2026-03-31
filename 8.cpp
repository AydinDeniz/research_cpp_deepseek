#include <iostream>
#include <vector>

class MemoryPool {
    struct BlockHeader {
        BlockHeader* next;
    };

    char* memory_block;
    BlockHeader* free_list;
    size_t block_size;
    size_t total_blocks;

    void initialize_free_list() {
        free_list = reinterpret_cast<BlockHeader*>(memory_block);
        BlockHeader* current = free_list;
        
        for (size_t i = 0; i < total_blocks - 1; ++i) {
            current->next = reinterpret_cast<BlockHeader*>(
                reinterpret_cast<char*>(current) + block_size);
            current = current->next;
        }
        current->next = nullptr;
    }

public:
    MemoryPool(size_t block_size, size_t num_blocks)
        : block_size(block_size), total_blocks(num_blocks) {
        // Ensure block size can contain header
        if (block_size < sizeof(BlockHeader)) {
            this->block_size = sizeof(BlockHeader);
        }
        
        memory_block = new char[block_size * num_blocks];
        initialize_free_list();
    }

    ~MemoryPool() {
        delete[] memory_block;
    }

    void* allocate() {
        if (!free_list) return nullptr;

        BlockHeader* allocated = free_list;
        free_list = free_list->next;
        return static_cast<void*>(allocated);
    }

    void deallocate(void* ptr) {
        if (!ptr) return;

        BlockHeader* header = static_cast<BlockHeader*>(ptr);
        header->next = free_list;
        free_list = header;
    }

    // Prevent copying
    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;
};

// Example usage
int main() {
    const size_t BLOCK_SIZE = 256;
    const size_t NUM_BLOCKS = 5;
    
    MemoryPool pool(BLOCK_SIZE, NUM_BLOCKS);
    std::vector<void*> allocated_blocks;

    // Allocate all blocks
    for (size_t i = 0; i < NUM_BLOCKS; ++i) {
        void* block = pool.allocate();
        if (block) {
            std::cout << "Allocated block at: " << block << "\n";
            allocated_blocks.push_back(block);
        }
    }

    // Free all blocks
    for (void* block : allocated_blocks) {
        pool.deallocate(block);
        std::cout << "Freed block at: " << block << "\n";
    }
    allocated_blocks.clear();

    // Allocate again to demonstrate reuse
    std::cout << "\nReallocating...\n";
    for (size_t i = 0; i < 3; ++i) {
        void* block = pool.allocate();
        if (block) {
            std::cout << "Reallocated block at: " << block << "\n";
            allocated_blocks.push_back(block);
        }
    }

    return 0;
}