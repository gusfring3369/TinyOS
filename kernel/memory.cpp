#include "memory.h"

#include "logger.h"

namespace tinyos {

MemoryManager::MemoryManager(std::size_t arena_size) : arena_(arena_size, 0) {
    blocks_.push_back(Block{0, arena_size, true});
    LOG_INFO("MEM") << "arena initialized, " << arena_size << " bytes";
}

void* MemoryManager::allocate(std::size_t size) {
    if (size == 0) return nullptr;
    std::lock_guard<std::mutex> lk(mu_);

    for (auto it = blocks_.begin(); it != blocks_.end(); ++it) {
        if (!it->free || it->size < size) continue;

        // First-fit: split if there's leftover.
        std::size_t offset = it->offset;
        if (it->size > size) {
            Block remainder{offset + size, it->size - size, true};
            it->size = size;
            it->free = false;
            auto insert_at = std::next(it);
            blocks_.insert(insert_at, remainder);
        } else {
            it->free = false;
        }

        void* ptr = arena_.data() + offset;
        LOG_INFO("MEM") << "alloc " << size << " bytes @ offset " << offset
                        << " (ptr=" << ptr << ")";
        return ptr;
    }

    LOG_WARN("MEM") << "alloc " << size << " bytes failed: out of memory";
    return nullptr;
}

bool MemoryManager::free(void* ptr) {
    if (!ptr) return false;
    std::lock_guard<std::mutex> lk(mu_);

    auto* base = arena_.data();
    if (ptr < base || ptr >= base + arena_.size()) {
        LOG_ERROR("MEM") << "free: pointer " << ptr << " is outside the arena";
        return false;
    }

    std::size_t target_offset = static_cast<std::uint8_t*>(ptr) - base;
    auto it = blocks_.begin();
    for (; it != blocks_.end(); ++it) {
        if (it->offset == target_offset) break;
    }
    if (it == blocks_.end() || it->free) {
        LOG_ERROR("MEM") << "free: no live allocation at offset " << target_offset;
        return false;
    }

    it->free = true;
    std::size_t freed = it->size;

    // Coalesce with next neighbor.
    auto nxt = std::next(it);
    if (nxt != blocks_.end() && nxt->free) {
        it->size += nxt->size;
        blocks_.erase(nxt);
    }
    // Coalesce with previous neighbor.
    if (it != blocks_.begin()) {
        auto prev = std::prev(it);
        if (prev->free) {
            prev->size += it->size;
            blocks_.erase(it);
            it = prev;
        }
    }

    LOG_INFO("MEM") << "free  " << freed << " bytes @ offset " << target_offset
                    << " (block now " << it->size << " bytes)";
    return true;
}

MemoryManager::Stats MemoryManager::stats() const {
    std::lock_guard<std::mutex> lk(mu_);
    Stats s{arena_.size(), 0, 0, blocks_.size(), 0, 0};
    for (const auto& b : blocks_) {
        if (b.free) {
            s.free_bytes += b.size;
            s.free_block_count++;
            if (b.size > s.largest_free_block) s.largest_free_block = b.size;
        } else {
            s.used_bytes += b.size;
        }
    }
    return s;
}

std::vector<MemoryManager::BlockInfo> MemoryManager::dumpBlocks() const {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<BlockInfo> out;
    out.reserve(blocks_.size());
    for (const auto& b : blocks_) {
        out.push_back({b.offset, b.size, b.free});
    }
    return out;
}

} // namespace tinyos
