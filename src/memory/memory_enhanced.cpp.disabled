#include "memory/memory.hpp"
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace UniversalEmulator {
namespace Memory {

// TLB Entry implementation
TLBEntry::TLBEntry() : virtual_page(0), physical_page(0), flags(0), last_access(0) {}

bool TLBEntry::is_valid() const {
    return flags & TLB_VALID;
}

bool TLBEntry::is_writable() const {
    return flags & TLB_WRITABLE;
}

bool TLBEntry::is_cacheable() const {
    return flags & TLB_CACHEABLE;
}

// Watchpoint implementation
Watchpoint::Watchpoint(uint32_t addr, uint32_t sz, WatchType t, WatchCallback cb)
    : address(addr), size(sz), type(t), callback(std::move(cb)), enabled(true) {}

bool Watchpoint::matches(uint32_t addr, WatchType access_type) const {
    if (!enabled) return false;
    if (addr < address || addr >= address + size) return false;
    return (type & access_type) != WatchType::NONE;
}

// Memory Compression implementation
MemoryCompression::MemoryCompression() : compression_enabled(true) {}

std::vector<uint8_t> MemoryCompression::compress(const uint8_t* data, size_t size) {
    if (!compression_enabled || size < MIN_COMPRESSION_SIZE) {
        return std::vector<uint8_t>(data, data + size);
    }
    
    // Simple run-length encoding for demonstration
    // In a real implementation, you'd use LZ4 or similar
    std::vector<uint8_t> compressed;
    compressed.reserve(size / 2); // Estimate
    
    for (size_t i = 0; i < size;) {
        uint8_t value = data[i];
        size_t count = 1;
        
        while (i + count < size && data[i + count] == value && count < 255) {
            count++;
        }
        
        if (count > 3) {
            compressed.push_back(0xFF); // Marker for RLE
            compressed.push_back(static_cast<uint8_t>(count));
            compressed.push_back(value);
        } else {
            for (size_t j = 0; j < count; ++j) {
                compressed.push_back(value);
            }
        }
        i += count;
    }
    
    return compressed;
}

std::vector<uint8_t> MemoryCompression::decompress(const std::vector<uint8_t>& compressed) {
    std::vector<uint8_t> decompressed;
    decompressed.reserve(compressed.size() * 2); // Estimate
    
    for (size_t i = 0; i < compressed.size();) {
        if (compressed[i] == 0xFF && i + 2 < compressed.size()) {
            // RLE sequence
            uint8_t count = compressed[i + 1];
            uint8_t value = compressed[i + 2];
            for (uint8_t j = 0; j < count; ++j) {
                decompressed.push_back(value);
            }
            i += 3;
        } else {
            decompressed.push_back(compressed[i]);
            i++;
        }
    }
    
    return decompressed;
}

// Enhanced MMU implementation
EnhancedMMU::EnhancedMMU(size_t total_size) 
    : memory_size(total_size)
    , page_size(4096)
    , tlb_hits(0)
    , tlb_misses(0)
    , watchpoint_id_counter(0) {
    
    // Initialize physical memory
    physical_memory.resize(memory_size);
    std::fill(physical_memory.begin(), physical_memory.end(), 0);
    
    // Initialize page tables
    num_pages = memory_size / page_size;
    page_table.resize(num_pages);
    for (size_t i = 0; i < num_pages; ++i) {
        page_table[i].physical_address = i * page_size;
        page_table[i].flags = PAGE_PRESENT | PAGE_READABLE | PAGE_WRITABLE;
        page_table[i].reference_count = 0;
    }
    
    // Initialize TLB
    std::fill(tlb.begin(), tlb.end(), TLBEntry{});
    
    // Initialize compression regions
    compressed_regions.clear();
}

EnhancedMMU::~EnhancedMMU() = default;

uint8_t EnhancedMMU::read8(uint32_t address) {
    uint32_t physical_addr = translate_address(address, false);
    check_watchpoints(address, WatchType::READ);
    
    if (physical_addr >= memory_size) {
        throw std::runtime_error("Memory access violation: address out of bounds");
    }
    
    return physical_memory[physical_addr];
}

uint16_t EnhancedMMU::read16(uint32_t address) {
    if (address + 1 >= memory_size) {
        throw std::runtime_error("Memory access violation: 16-bit read out of bounds");
    }
    
    uint32_t physical_addr = translate_address(address, false);
    check_watchpoints(address, WatchType::READ);
    
    // Handle endianness (little-endian assumed)
    return physical_memory[physical_addr] | 
           (static_cast<uint16_t>(physical_memory[physical_addr + 1]) << 8);
}

uint32_t EnhancedMMU::read32(uint32_t address) {
    if (address + 3 >= memory_size) {
        throw std::runtime_error("Memory access violation: 32-bit read out of bounds");
    }
    
    uint32_t physical_addr = translate_address(address, false);
    check_watchpoints(address, WatchType::READ);
    
    // Handle endianness (little-endian assumed)
    return physical_memory[physical_addr] |
           (static_cast<uint32_t>(physical_memory[physical_addr + 1]) << 8) |
           (static_cast<uint32_t>(physical_memory[physical_addr + 2]) << 16) |
           (static_cast<uint32_t>(physical_memory[physical_addr + 3]) << 24);
}

void EnhancedMMU::write8(uint32_t address, uint8_t value) {
    uint32_t physical_addr = translate_address(address, true);
    check_watchpoints(address, WatchType::WRITE);
    
    if (physical_addr >= memory_size) {
        throw std::runtime_error("Memory access violation: write address out of bounds");
    }
    
    physical_memory[physical_addr] = value;
}

void EnhancedMMU::write16(uint32_t address, uint16_t value) {
    if (address + 1 >= memory_size) {
        throw std::runtime_error("Memory access violation: 16-bit write out of bounds");
    }
    
    uint32_t physical_addr = translate_address(address, true);
    check_watchpoints(address, WatchType::WRITE);
    
    // Handle endianness (little-endian assumed)
    physical_memory[physical_addr] = static_cast<uint8_t>(value & 0xFF);
    physical_memory[physical_addr + 1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

void EnhancedMMU::write32(uint32_t address, uint32_t value) {
    if (address + 3 >= memory_size) {
        throw std::runtime_error("Memory access violation: 32-bit write out of bounds");
    }
    
    uint32_t physical_addr = translate_address(address, true);
    check_watchpoints(address, WatchType::WRITE);
    
    // Handle endianness (little-endian assumed)
    physical_memory[physical_addr] = static_cast<uint8_t>(value & 0xFF);
    physical_memory[physical_addr + 1] = static_cast<uint8_t>((value >> 8) & 0xFF);
    physical_memory[physical_addr + 2] = static_cast<uint8_t>((value >> 16) & 0xFF);
    physical_memory[physical_addr + 3] = static_cast<uint8_t>((value >> 24) & 0xFF);
}

uint32_t EnhancedMMU::translate_address(uint32_t virtual_addr, bool is_write) {
    uint32_t page_num = virtual_addr / page_size;
    uint32_t offset = virtual_addr % page_size;
    
    // Check TLB first
    size_t tlb_index = page_num % TLB_SIZE;
    TLBEntry& entry = tlb[tlb_index];
    
    if (entry.is_valid() && entry.virtual_page == page_num) {
        // TLB hit
        tlb_hits++;
        entry.last_access = get_current_time();
        
        if (is_write && !entry.is_writable()) {
            throw std::runtime_error("Page fault: write to read-only page");
        }
        
        return entry.physical_page * page_size + offset;
    }
    
    // TLB miss - consult page table
    tlb_misses++;
    
    if (page_num >= page_table.size()) {
        throw std::runtime_error("Page fault: invalid virtual address");
    }
    
    const PageTableEntry& pte = page_table[page_num];
    if (!(pte.flags & PAGE_PRESENT)) {
        throw std::runtime_error("Page fault: page not present");
    }
    
    if (is_write && !(pte.flags & PAGE_WRITABLE)) {
        throw std::runtime_error("Page fault: write to read-only page");
    }
    
    // Update TLB
    entry.virtual_page = page_num;
    entry.physical_page = pte.physical_address / page_size;
    entry.flags = TLB_VALID;
    if (pte.flags & PAGE_WRITABLE) entry.flags |= TLB_WRITABLE;
    if (pte.flags & PAGE_CACHEABLE) entry.flags |= TLB_CACHEABLE;
    entry.last_access = get_current_time();
    
    return pte.physical_address + offset;
}

void EnhancedMMU::flush_tlb() {
    std::fill(tlb.begin(), tlb.end(), TLBEntry{});
}

void EnhancedMMU::flush_tlb_entry(uint32_t virtual_page) {
    for (auto& entry : tlb) {
        if (entry.is_valid() && entry.virtual_page == virtual_page) {
            entry = TLBEntry{};
            break;
        }
    }
}

uint32_t EnhancedMMU::add_watchpoint(uint32_t address, uint32_t size, WatchType type, WatchCallback callback) {
    uint32_t id = ++watchpoint_id_counter;
    watchpoints[id] = Watchpoint(address, size, type, std::move(callback));
    return id;
}

void EnhancedMMU::remove_watchpoint(uint32_t id) {
    watchpoints.erase(id);
}

void EnhancedMMU::enable_watchpoint(uint32_t id, bool enabled) {
    auto it = watchpoints.find(id);
    if (it != watchpoints.end()) {
        it->second.enabled = enabled;
    }
}

void EnhancedMMU::check_watchpoints(uint32_t address, WatchType access_type) {
    for (auto& [id, watchpoint] : watchpoints) {
        if (watchpoint.matches(address, access_type)) {
            watchpoint.callback(address, access_type);
        }
    }
}

void EnhancedMMU::compress_region(uint32_t start_addr, uint32_t size) {
    if (size < MemoryCompression::MIN_COMPRESSION_SIZE) {
        return; // Too small to compress
    }
    
    uint32_t physical_start = translate_address(start_addr, false);
    if (physical_start + size > memory_size) {
        throw std::runtime_error("Compression region out of bounds");
    }
    
    // Compress the region
    std::vector<uint8_t> compressed = compressor.compress(&physical_memory[physical_start], size);
    
    // Store compressed data
    CompressedRegion region;
    region.original_address = start_addr;
    region.original_size = size;
    region.compressed_data = std::move(compressed);
    
    compressed_regions[start_addr] = std::move(region);
    
    // Mark region as compressed in page table
    uint32_t start_page = start_addr / page_size;
    uint32_t end_page = (start_addr + size - 1) / page_size;
    for (uint32_t page = start_page; page <= end_page; ++page) {
        if (page < page_table.size()) {
            page_table[page].flags |= PAGE_COMPRESSED;
        }
    }
}

void EnhancedMMU::decompress_region(uint32_t start_addr) {
    auto it = compressed_regions.find(start_addr);
    if (it == compressed_regions.end()) {
        return; // Region not compressed
    }
    
    const CompressedRegion& region = it->second;
    std::vector<uint8_t> decompressed = compressor.decompress(region.compressed_data);
    
    if (decompressed.size() != region.original_size) {
        throw std::runtime_error("Decompression size mismatch");
    }
    
    uint32_t physical_start = translate_address(start_addr, false);
    std::memcpy(&physical_memory[physical_start], decompressed.data(), decompressed.size());
    
    // Mark region as no longer compressed
    uint32_t start_page = start_addr / page_size;
    uint32_t end_page = (start_addr + region.original_size - 1) / page_size;
    for (uint32_t page = start_page; page <= end_page; ++page) {
        if (page < page_table.size()) {
            page_table[page].flags &= ~PAGE_COMPRESSED;
        }
    }
    
    compressed_regions.erase(it);
    flush_tlb(); // Invalidate TLB after decompression
}

MemoryStats EnhancedMMU::get_stats() const {
    MemoryStats stats;
    stats.total_size = memory_size;
    stats.pages_used = 0;
    stats.pages_compressed = 0;
    stats.tlb_hits = tlb_hits;
    stats.tlb_misses = tlb_misses;
    stats.watchpoints_active = 0;
    
    // Count used and compressed pages
    for (const auto& pte : page_table) {
        if (pte.flags & PAGE_PRESENT) {
            stats.pages_used++;
        }
        if (pte.flags & PAGE_COMPRESSED) {
            stats.pages_compressed++;
        }
    }
    
    // Count active watchpoints
    for (const auto& [id, wp] : watchpoints) {
        if (wp.enabled) {
            stats.watchpoints_active++;
        }
    }
    
    return stats;
}

uint64_t EnhancedMMU::get_current_time() {
    // Simple time counter - in real implementation would use high resolution timer
    static uint64_t time_counter = 0;
    return ++time_counter;
}

} // namespace Memory
} // namespace UniversalEmulator
