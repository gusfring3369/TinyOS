#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <mutex>
#include <vector>

namespace tinyos {

// Simple first-fit allocator over a fixed byte arena.
//
// We keep a linked list of blocks. Each block is contiguous in the arena and
// has a size + a "free" flag. allocate() finds the first block big enough,
// splits it if there's leftover, and returns a pointer into the arena.
// free() flips the block back to free and coalesces with neighbors.
class MemoryManager {
public:
    explicit MemoryManager(std::size_t arena_size = 1024 * 1024); // 1 MiB default
    ~MemoryManager() = default;

    // Returns nullptr if no block large enough exists.
    void* allocate(std::size_t size);

    // Returns true on success, false if the pointer wasn't a live allocation.
    bool free(void* ptr);

    struct Stats {
        std::size_t total_bytes;
        std::size_t used_bytes;
        std::size_t free_bytes;
        std::size_t block_count;
        std::size_t free_block_count;
        std::size_t largest_free_block;
    };
    Stats stats() const;

    struct BlockInfo {
        std::size_t offset;
        std::size_t size;
        bool free;
    };
    std::vector<BlockInfo> dumpBlocks() const;

private:
    struct Block {
        std::size_t offset;   // offset into arena_
        std::size_t size;     // payload size (excludes overhead, since we track
                              // metadata out-of-band in this list)
        bool free;
    };

    mutable std::mutex mu_;
    std::vector<std::uint8_t> arena_;
    std::list<Block> blocks_;     // sorted by offset
};

} // namespace tinyos
