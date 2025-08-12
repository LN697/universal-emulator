#include "memory/memory.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <cstring>
#include <chrono>
#include <thread>
#include <iostream>

namespace Emulator::Memory {
    
    MMU::MMU(u32 address_space_size, u32 tlb_size, u32 cache_size)
        : address_space_size_(address_space_size), tlb_size_(tlb_size) {
        
        memory_.resize(address_space_size, 0);
        tlb_.resize(tlb_size);
        
        // Initialize cache levels
        CacheLevel l1_cache;
        l1_cache.size = cache_size;
        l1_cache.line_size = 64;
        l1_cache.associativity = 4;
        l1_cache.cache_data.resize(cache_size / l1_cache.line_size);
        l1_cache.valid_bits.resize(cache_size / l1_cache.line_size);
        l1_cache.tag_array.resize(cache_size / l1_cache.line_size);
        
        for (auto& set : l1_cache.cache_data) {
            set.resize(l1_cache.associativity, 0);
        }
        for (auto& set : l1_cache.valid_bits) {
            set.resize(l1_cache.associativity, false);
        }
        for (auto& set : l1_cache.tag_array) {
            set.resize(l1_cache.associativity, 0);
        }
        
        cache_levels_.push_back(std::move(l1_cache));
        
        // Initialize prefetching thread
        if (prefetch_enabled_) {
            prefetch_active_ = true;
            prefetch_thread_ = std::thread(&MMU::PrefetchWorker, this);
        }
        
        last_access_time_ = std::chrono::high_resolution_clock::now();
    }
    
    MemoryAccessResult MMU::Read8(Address address) {
        auto start_time = std::chrono::high_resolution_clock::now();
        MemoryAccessResult result;
        
        // Check for attached devices first
        auto device = GetDevice(address);
        if (device) {
            auto device_result = device->Read(address, 1);
            result.success = device_result.success;
            result.data = device_result.data & 0xFF;
            result.cycles = device_result.cycles;
            return result;
        }
        
        // TLB lookup for address translation
        Address physical_address = TranslateAddress(address);
        result.physical_address = physical_address;
        result.tlb_hit = (physical_address != address); // If translation occurred
        
        // Check memory protection
        if (!CheckAccess(address, MemoryAccessType::READ)) {
            result.success = false;
            result.interrupt_type = Core::InterruptType::MEMORY_PROTECTION;
            result.triggered_interrupt = true;
            return result;
        }
        
        // Cache lookup
        u32 cached_data;
        bool cache_hit = CacheLookup(physical_address, cached_data, 1);
        result.cache_hit = cache_hit;
        
        if (cache_hit) {
            result.data = cached_data & 0xFF;
            result.cycles = 1; // Cache hit is fast
        } else {
            // Physical memory access
            if (physical_address >= memory_.size()) {
                result.success = false;
                return result;
            }
            
            std::shared_lock<std::shared_mutex> lock(memory_mutex_);
            result.data = memory_[physical_address];
            
            // Store in cache
            CacheStore(physical_address, result.data, 1);
            
            // Calculate timing
            auto region = FindRegion(address);
            result.cycles = region ? region->timing.CalculateAccessTime(MemoryAccessType::READ, false) : 1;
        }
        
        // Trigger watchpoints
        TriggerWatchpoints(address, result.data, MemoryAccessType::READ);
        
        // Update statistics
        UpdateAccessStatistics(result.cycles, cache_hit, result.tlb_hit);
        stats_.total_reads++;
        
        // Add to prefetch queue if enabled
        if (prefetch_enabled_) {
            AddToPrefetchQueue(address + 1);
        }
        
        result.success = true;
        return result;
    }
            }
        }
        
        if (address < memory_.size()) {
            result.success = true;
            result.data = memory_[address];
            result.cycles = 1;
            
            // Cache the result
            if (cache_enabled_) {
                cache_[address] = result.data;
            }
            
            // Trigger read callback if registered
            TriggerCallback(address, result.data, Core::MemoryAccessType::READ);
        }
        
        return result;
    }
    
    MemoryAccessResult MMU::Read16(Address address) {
        MemoryAccessResult result;
        auto low = Read8(address);
        auto high = Read8(address + 1);
        
        if (low.success && high.success) {
            result.success = true;
            result.data = low.data | (static_cast<u16>(high.data) << 8);
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    MemoryAccessResult MMU::Read32(Address address) {
        MemoryAccessResult result;
        auto low = Read16(address);
        auto high = Read16(address + 2);
        
        if (low.success && high.success) {
            result.success = true;
            result.data = low.data | (static_cast<u32>(high.data) << 16);
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    MemoryAccessResult MMU::Write8(Address address, u8 value) {
        std::lock_guard<std::mutex> lock(memory_mutex_);
        MemoryAccessResult result;
        
        address = ResolveAddress(address);
        
        if (!CheckPermissions(address, Core::MemoryAccessType::WRITE)) {
            result.success = false;
            return result;
        }
        
        if (address < memory_.size()) {
            memory_[address] = value;
            result.success = true;
            result.cycles = 1;
            
            // Invalidate cache for this address
            InvalidateCache(address);
            
            // Trigger write callback if registered
            TriggerCallback(address, value, Core::MemoryAccessType::WRITE);
        }
        
        return result;
    }
    
    MemoryAccessResult MMU::Write16(Address address, u16 value) {
        MemoryAccessResult result;
        auto low = Write8(address, static_cast<u8>(value & 0xFF));
        auto high = Write8(address + 1, static_cast<u8>((value >> 8) & 0xFF));
        
        if (low.success && high.success) {
            result.success = true;
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    MemoryAccessResult MMU::Write32(Address address, u32 value) {
        MemoryAccessResult result;
        auto low = Write16(address, static_cast<u16>(value & 0xFFFF));
        auto high = Write16(address + 2, static_cast<u16>((value >> 16) & 0xFFFF));
        
        if (low.success && high.success) {
            result.success = true;
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    bool MMU::ReadBlock(Address address, u8* buffer, u32 size) {
        if (!buffer) return false;
        
        for (u32 i = 0; i < size; ++i) {
            auto result = Read8(address + i);
            if (!result.success) return false;
            buffer[i] = result.data;
        }
        
        return true;
    }
    
    bool MMU::WriteBlock(Address address, const u8* buffer, u32 size) {
        if (!buffer) return false;
        
        for (u32 i = 0; i < size; ++i) {
            auto result = Write8(address + i, buffer[i]);
            if (!result.success) return false;
        }
        
        return true;
    }
    
    bool MMU::MapRegion(const MemoryRegion& region) {
        // Check for overlapping regions
        for (const auto& existing : regions_) {
            if ((region.start_address >= existing.start_address && 
                 region.start_address <= existing.end_address) ||
                (region.end_address >= existing.start_address && 
                 region.end_address <= existing.end_address)) {
                return false; // Overlap detected
            }
        }
        
        regions_.push_back(region);
        return true;
    }
    
    bool MMU::UnmapRegion(Address start_address) {
        auto it = std::remove_if(regions_.begin(), regions_.end(),
            [start_address](const MemoryRegion& region) {
                return region.start_address == start_address;
            });
        
        bool removed = it != regions_.end();
        regions_.erase(it, regions_.end());
        return removed;
    }
    
    std::vector<MemoryRegion> MMU::GetMappedRegions() const {
        return regions_;
    }
    
    void MMU::SetReadCallback(Address address, Core::MemoryAccessCallback callback) {
        read_callbacks_[address] = callback;
    }
    
    void MMU::SetWriteCallback(Address address, Core::MemoryAccessCallback callback) {
        write_callbacks_[address] = callback;
    }
    
    void MMU::ClearCallbacks(Address address) {
        read_callbacks_.erase(address);
        write_callbacks_.erase(address);
    }
    
    void MMU::Clear() {
        std::fill(memory_.begin(), memory_.end(), 0);
        FlushCache();
    }
    
    u32 MMU::GetTotalSize() const {
        return address_space_size_;
    }
    
    bool MMU::IsValidAddress(Address address) const {
        return address < address_space_size_;
    }
    
    void MMU::SetBank(u8 bank_id, Address start_address, u32 size, u8* data) {
        Bank bank;
        bank.id = bank_id;
        bank.mapped_address = start_address;
        bank.size = size;
        bank.data = data;
        bank.active = false;
        
        banks_[bank_id] = bank;
    }
    
    void MMU::SwitchBank(u8 bank_id, Address mapped_address) {
        auto it = banks_.find(bank_id);
        if (it != banks_.end()) {
            // Deactivate all banks at this address
            for (auto& [id, bank] : banks_) {
                if (bank.mapped_address == mapped_address) {
                    bank.active = false;
                }
            }
            
            // Activate the requested bank
            it->second.active = true;
            it->second.mapped_address = mapped_address;
            
            // Invalidate cache for the affected region
            InvalidateCache(mapped_address, it->second.size);
        }
    }
    
    u8 MMU::GetCurrentBank(Address address) const {
        for (const auto& [id, bank] : banks_) {
            if (bank.active && 
                address >= bank.mapped_address && 
                address < bank.mapped_address + bank.size) {
                return id;
            }
        }
        return 0; // Default bank
    }
    
    void MMU::SetMirror(Address source_start, Address source_end, 
                       Address mirror_start, Address mirror_end) {
        Mirror mirror;
        mirror.source_start = source_start;
        mirror.source_end = source_end;
        mirror.mirror_start = mirror_start;
        mirror.mirror_end = mirror_end;
        
        mirrors_.push_back(mirror);
    }
    
    void MMU::RemoveMirror(Address mirror_start) {
        auto it = std::remove_if(mirrors_.begin(), mirrors_.end(),
            [mirror_start](const Mirror& mirror) {
                return mirror.mirror_start == mirror_start;
            });
        
        mirrors_.erase(it, mirrors_.end());
    }
    
    bool MMU::DMATransfer(Address source, Address destination, u32 size) {
        for (u32 i = 0; i < size; ++i) {
            auto result = Read8(source + i);
            if (!result.success) return false;
            
            auto write_result = Write8(destination + i, result.data);
            if (!write_result.success) return false;
        }
        
        if (dma_callback_) {
            dma_callback_(source, destination, size);
        }
        
        return true;
    }
    
    void MMU::SetDMACallback(std::function<void(Address, Address, u32)> callback) {
        dma_callback_ = callback;
    }
    
    void MMU::FlushCache() {
        cache_.clear();
    }
    
    void MMU::InvalidateCache(Address address, u32 size) {
        for (u32 i = 0; i < size; ++i) {
            cache_.erase(address + i);
        }
    }
    
    std::string MMU::GetMemoryMap() const {
        std::string map = "Memory Map:\n";
        for (const auto& region : regions_) {
            map += "  " + region.name + ": " + 
                   std::to_string(region.start_address) + " - " + 
                   std::to_string(region.end_address) + "\n";
        }
        return map;
    }
    
    std::vector<u8> MMU::DumpRegion(Address start, u32 size) const {
        std::vector<u8> dump(size);
        for (u32 i = 0; i < size; ++i) {
            if (start + i < memory_.size()) {
                dump[i] = memory_[start + i];
            }
        }
        return dump;
    }
    
    Address MMU::ResolveAddress(Address address) const {
        // Check for mirrors
        for (const auto& mirror : mirrors_) {
            if (address >= mirror.mirror_start && address <= mirror.mirror_end) {
                u32 offset = address - mirror.mirror_start;
                u32 source_size = mirror.source_end - mirror.source_start + 1;
                return mirror.source_start + (offset % source_size);
            }
        }
        
        return address;
    }
    
    bool MMU::CheckPermissions(Address address, Core::MemoryAccessType access_type) const {
        const MemoryRegion* region = FindRegion(address);
        if (!region) return true; // No specific region, allow access
        
        switch (access_type) {
            case Core::MemoryAccessType::READ:
            case Core::MemoryAccessType::DMA_READ:
                return region->readable;
            case Core::MemoryAccessType::WRITE:
            case Core::MemoryAccessType::DMA_WRITE:
                return region->writable;
            case Core::MemoryAccessType::EXECUTE:
                return region->executable;
            default:
                return false;
        }
    }
    
    void MMU::TriggerCallback(Address address, u8 value, Core::MemoryAccessType access_type) {
        auto callback_it = (access_type == Core::MemoryAccessType::READ) ? 
                          read_callbacks_.find(address) : 
                          write_callbacks_.find(address);
        
        if (callback_it != 
            ((access_type == Core::MemoryAccessType::READ) ? 
             read_callbacks_.end() : 
             write_callbacks_.end())) {
            callback_it->second(address, value, access_type);
        }
    }
    
    MemoryRegion* MMU::FindRegion(Address address) {
        for (auto& region : regions_) {
            if (region.Contains(address)) {
                return &region;
            }
        }
        return nullptr;
    }
    
    const MemoryRegion* MMU::FindRegion(Address address) const {
        for (const auto& region : regions_) {
            if (region.Contains(address)) {
                return &region;
            }
        }
        return nullptr;
    }
    
    // ROM Implementation
    ROM::ROM(u32 size) : data_(size, 0) {}
    
    ROM::ROM(const std::vector<u8>& data) : data_(data) {}
    
    bool ROM::LoadFromFile(const std::string& file_path) {
        std::ifstream file(file_path, std::ios::binary);
        if (!file.is_open()) {
            return false;
        }
        
        file.seekg(0, std::ios::end);
        size_t file_size = file.tellg();
        file.seekg(0, std::ios::beg);
        
        data_.resize(file_size);
        file.read(reinterpret_cast<char*>(data_.data()), file_size);
        
        return file.good();
    }
    
    bool ROM::LoadFromData(const std::vector<u8>& data) {
        data_ = data;
        return true;
    }
    
    MemoryAccessResult ROM::Read8(Address address) {
        MemoryAccessResult result;
        
        if (address < data_.size()) {
            result.success = true;
            result.data = data_[address];
            result.cycles = 1;
        }
        
        return result;
    }
    
    MemoryAccessResult ROM::Read16(Address address) {
        MemoryAccessResult result;
        auto low = Read8(address);
        auto high = Read8(address + 1);
        
        if (low.success && high.success) {
            result.success = true;
            result.data = low.data | (static_cast<u16>(high.data) << 8);
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    MemoryAccessResult ROM::Read32(Address address) {
        MemoryAccessResult result;
        auto low = Read16(address);
        auto high = Read16(address + 2);
        
        if (low.success && high.success) {
            result.success = true;
            result.data = low.data | (static_cast<u32>(high.data) << 16);
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    MemoryAccessResult ROM::Write8(Address address, u8 value) {
        MemoryAccessResult result;
        result.success = false; // ROM is read-only by default
        return result;
    }
    
    MemoryAccessResult ROM::Write16(Address address, u16 value) {
        MemoryAccessResult result;
        result.success = false; // ROM is read-only by default
        return result;
    }
    
    MemoryAccessResult ROM::Write32(Address address, u32 value) {
        MemoryAccessResult result;
        result.success = false; // ROM is read-only by default
        return result;
    }
    
    bool ROM::ReadBlock(Address address, u8* buffer, u32 size) {
        if (!buffer || address + size > data_.size()) {
            return false;
        }
        
        std::memcpy(buffer, data_.data() + address, size);
        return true;
    }
    
    bool ROM::WriteBlock(Address address, const u8* buffer, u32 size) {
        return false; // ROM is read-only
    }
    
    std::vector<MemoryRegion> ROM::GetMappedRegions() const {
        std::vector<MemoryRegion> regions;
        if (!data_.empty()) {
            MemoryRegion region(0, data_.size(), "ROM");
            region.writable = false;
            region.executable = true;
            regions.push_back(region);
        }
        return regions;
    }
    
    void ROM::Clear() {
        std::fill(data_.begin(), data_.end(), 0);
    }
    
    u32 ROM::GetTotalSize() const {
        return data_.size();
    }
    
    bool ROM::IsValidAddress(Address address) const {
        return address < data_.size();
    }
    
    u32 ROM::CalculateChecksum() const {
        u32 checksum = 0;
        for (u8 byte : data_) {
            checksum += byte;
        }
        return checksum;
    }
    
    // RAM Implementation
    RAM::RAM(u32 size) : data_(size, 0) {}
    
    MemoryAccessResult RAM::Read8(Address address) {
        MemoryAccessResult result;
        
        if (address < data_.size()) {
            result.success = true;
            result.data = data_[address];
            result.cycles = 1;
        }
        
        return result;
    }
    
    MemoryAccessResult RAM::Read16(Address address) {
        MemoryAccessResult result;
        auto low = Read8(address);
        auto high = Read8(address + 1);
        
        if (low.success && high.success) {
            result.success = true;
            result.data = low.data | (static_cast<u16>(high.data) << 8);
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    MemoryAccessResult RAM::Read32(Address address) {
        MemoryAccessResult result;
        auto low = Read16(address);
        auto high = Read16(address + 2);
        
        if (low.success && high.success) {
            result.success = true;
            result.data = low.data | (static_cast<u32>(high.data) << 16);
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    MemoryAccessResult RAM::Write8(Address address, u8 value) {
        MemoryAccessResult result;
        
        if (address < data_.size()) {
            data_[address] = value;
            result.success = true;
            result.cycles = 1;
        }
        
        return result;
    }
    
    MemoryAccessResult RAM::Write16(Address address, u16 value) {
        MemoryAccessResult result;
        auto low = Write8(address, static_cast<u8>(value & 0xFF));
        auto high = Write8(address + 1, static_cast<u8>((value >> 8) & 0xFF));
        
        if (low.success && high.success) {
            result.success = true;
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    MemoryAccessResult RAM::Write32(Address address, u32 value) {
        MemoryAccessResult result;
        auto low = Write16(address, static_cast<u16>(value & 0xFFFF));
        auto high = Write16(address + 2, static_cast<u16>((value >> 16) & 0xFFFF));
        
        if (low.success && high.success) {
            result.success = true;
            result.cycles = low.cycles + high.cycles;
        }
        
        return result;
    }
    
    bool RAM::ReadBlock(Address address, u8* buffer, u32 size) {
        if (!buffer || address + size > data_.size()) {
            return false;
        }
        
        std::memcpy(buffer, data_.data() + address, size);
        return true;
    }
    
    bool RAM::WriteBlock(Address address, const u8* buffer, u32 size) {
        if (!buffer || address + size > data_.size()) {
            return false;
        }
        
        std::memcpy(data_.data() + address, buffer, size);
        return true;
    }
    
    std::vector<MemoryRegion> RAM::GetMappedRegions() const {
        std::vector<MemoryRegion> regions;
        if (!data_.empty()) {
            MemoryRegion region(0, data_.size(), "RAM");
            regions.push_back(region);
        }
        return regions;
    }
    
    void RAM::Clear() {
        std::fill(data_.begin(), data_.end(), 0);
    }
    
    u32 RAM::GetTotalSize() const {
        return data_.size();
    }
    
    bool RAM::IsValidAddress(Address address) const {
        return address < data_.size();
    }
    
    void RAM::Fill(u8 value) {
        std::fill(data_.begin(), data_.end(), value);
    }
}
