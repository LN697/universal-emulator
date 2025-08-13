#pragma once

#include "core/types.hpp"
#include <un        CycleCount CalculateAccessTime(MemoryAccessType type, bool cache_h              bool HasPermission(MemoryAccessType access) const {
            switch (access) {
                case MemoryAccessType::read:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::WRITE_ONLY));
                case MemoryAccessType::write:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::read_ONLY));
                case MemoryAccessType::execute:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::NO_EXECUTE));asPermission(MemoryAccessType access) const {
            switch (access) {
                case MemoryAccessType::read:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::WRITE_ONLY));
                case MemoryAccessType::write:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::READ_ONLY));
                case MemoryAccessType::execute:lse) const {
            CycleCount base = (type == MemoryAccessType::read) ? read_latency : write_latency;dered_map>
#include <vector>
#include <functional>
#include <mutex>
#include <atomic>
#include <memory>
#include <chrono>
#include <thread>
#include <condition_variable>
#include <bitset>
#include <algorithm>

namespace Emulator::Memory {
    using namespace Core;
    
    /**
     * @brief Memory access types for more granular control
     */
    enum class MemoryAccessType : u8 {
        read = 0x01,
        write = 0x02,
        execute = 0x04,
        dma = 0x08,
        special = 0x10,
        all = 0xFF
    };

    /**
     * @brief Memory protection flags
     */
    enum class MemoryProtection : u32 {
        NONE = 0,
        READ_ONLY = 1 << 0,
        WRITE_ONLY = 1 << 1,
        NO_EXECUTE = 1 << 2,
        CACHE_DISABLE = 1 << 3,
        WRITE_THROUGH = 1 << 4,
        PRIVILEGED = 1 << 5,
        COPY_ON_WRITE = 1 << 6,
        LAZY_ALLOC = 1 << 7
    };

    /**
     * @brief Memory access latency simulation
     */
    struct MemoryTiming {
        CycleCount read_latency = 1;
        CycleCount write_latency = 1;
        CycleCount setup_cycles = 0;
        CycleCount refresh_penalty = 0;
        bool has_wait_states = false;
        
        CycleCount CalculateAccessTime(MemoryAccessType type, bool cache_hit = false) const {
            CycleCount base = (type == MemoryAccessType::READ) ? read_latency : write_latency;
            if (cache_hit) base = std::max(1u, base / 2);
            return base + setup_cycles + (has_wait_states ? 1 : 0);
        }
    };

    /**
     * @brief Translation Lookaside Buffer (TLB) entry for fast address translation
     */
    struct TLBEntry {
        Address virtual_address = 0;
        Address physical_address = 0;
        u32 page_size = 4096;
        MemoryProtection protection = MemoryProtection::NONE;
        u64 last_access_time = 0;
        bool valid = false;
        bool dirty = false;
        
        bool Matches(Address vaddr) const {
            return valid && (vaddr >= virtual_address && 
                           vaddr < virtual_address + page_size);
        }
    };

    /**
     * @brief Memory watchpoint for debugging and analysis
     */
    struct MemoryWatchpoint {
        Address start_address;
        Address end_address;
        MemoryAccessType trigger_types;
        std::function<void(Address, u32, MemoryAccessType)> callback;
        bool enabled = true;
        u64 hit_count = 0;
        
        bool ShouldTrigger(Address addr, MemoryAccessType type) const {
            return enabled && 
                   addr >= start_address && addr <= end_address &&
                   (static_cast<u8>(trigger_types) & static_cast<u8>(type)) != 0;
        }
    };

    /**
     * @brief Advanced memory region descriptor with enhanced capabilities
     */
    struct MemoryRegion {
        Address start_address;
        Address end_address;
        u32 size;
        MemoryProtection protection = MemoryProtection::NONE;
        MemoryTiming timing;
        std::string name;
        u8* physical_memory = nullptr;
        
        // Banking support
        u8 current_bank = 0;
        u32 bank_size = 0;
        u32 total_banks = 1;
        
        // Mirroring support
        bool is_mirrored = false;
        Address mirror_base = 0;
        u32 mirror_size = 0;
        
        MemoryRegion(Address start, u32 region_size, const std::string& region_name)
            : start_address(start), end_address(start + region_size - 1), 
              size(region_size), name(region_name) {}
              
        bool Contains(Address address) const {
            return address >= start_address && address <= end_address;
        }
        
        bool HasPermission(MemoryAccessType access) const {
            switch (access) {
                case MemoryAccessType::READ:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::WRITE_ONLY));
                case MemoryAccessType::WRITE:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::READ_ONLY));
                case MemoryAccessType::EXECUTE:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::NO_EXECUTE));
                default:
                    return true;
            }
        }
        
        Address TranslateAddress(Address vaddr) const {
            if (is_mirrored) {
                u32 offset = (vaddr - start_address) % mirror_size;
                return mirror_base + offset;
            }
            
            if (total_banks > 1) {
                u32 offset = (vaddr - start_address) % bank_size;
                return (current_bank * bank_size) + offset;
            }
            
            return vaddr - start_address;
        }
    };
    
    /**
     * @brief Banking controller interface for memory mappers
     */
    class IBankingController {
    public:
        virtual ~IBankingController() = default;
        virtual bool SwitchBank(u8 bank_id, Address base_address) = 0;
        virtual u8 GetCurrentBank(Address address) const = 0;
        virtual void Reset() = 0;
    };
    
    /**
     * @brief Enhanced memory access result with detailed information
     */
    struct MemoryAccessResult {
        bool success = false;
        u32 data = 0;
        CycleCount cycles = 1;
        bool triggered_interrupt = false;
        Core::InterruptType interrupt_type = Core::InterruptType::NONE;
        bool cache_hit = false;
        bool tlb_hit = false;
        bool triggered_watchpoint = false;
        Address physical_address = 0;
        MemoryProtection effective_protection = MemoryProtection::NONE;
    };
    
    /**
     * @brief Base memory interface
     */
    class IMemory {
    public:
        virtual ~IMemory() = default;
        
        // Basic memory operations
        virtual MemoryAccessResult Read8(Address address) = 0;
        virtual MemoryAccessResult Read16(Address address) = 0;
        virtual MemoryAccessResult Read32(Address address) = 0;
        
        virtual MemoryAccessResult Write8(Address address, u8 value) = 0;
        virtual MemoryAccessResult Write16(Address address, u16 value) = 0;
        virtual MemoryAccessResult Write32(Address address, u32 value) = 0;
        
        // Block operations
        virtual bool ReadBlock(Address address, u8* buffer, u32 size) = 0;
        virtual bool WriteBlock(Address address, const u8* buffer, u32 size) = 0;
        
        // Memory mapping
        virtual bool MapRegion(const MemoryRegion& region) = 0;
        virtual bool UnmapRegion(Address start_address) = 0;
        virtual std::vector<MemoryRegion> GetMappedRegions() const = 0;
        
        // Access control
        virtual void SetReadCallback(Address address, Core::MemoryAccessCallback callback) = 0;
        virtual void SetWriteCallback(Address address, Core::MemoryAccessCallback callback) = 0;
        virtual void ClearCallbacks(Address address) = 0;
        
        // Memory management
        virtual void Clear() = 0;
        virtual u32 GetTotalSize() const = 0;
        virtual bool IsValidAddress(Address address) const = 0;
    };
    
    /**
     * @brief Advanced Memory Management Unit with TLB, caching, and banking
     */
    class MMU : public IMemory {
    public:
        static constexpr u32 DEFAULT_TLB_SIZE = 64;
        static constexpr u32 DEFAULT_CACHE_SIZE = 1024;
        static constexpr u32 DEFAULT_PAGE_SIZE = 4096;
        
        explicit MMU(u32 address_space_size = 0x10000, 
                    u32 tlb_size = DEFAULT_TLB_SIZE,
                    u32 cache_size = DEFAULT_CACHE_SIZE);
        ~MMU() override = default;
        
        // IMemory implementation
        MemoryAccessResult Read8(Address address) override;
        MemoryAccessResult Read16(Address address) override;
        MemoryAccessResult Read32(Address address) override;
        
        MemoryAccessResult Write8(Address address, u8 value) override;
        MemoryAccessResult Write16(Address address, u16 value) override;
        MemoryAccessResult Write32(Address address, u32 value) override;
        
        bool ReadBlock(Address address, u8* buffer, u32 size) override;
        bool WriteBlock(Address address, const u8* buffer, u32 size) override;
        
        bool MapRegion(const MemoryRegion& region) override;
        bool UnmapRegion(Address start_address) override;
        std::vector<MemoryRegion> GetMappedRegions() const override;
        
        void SetReadCallback(Address address, Core::MemoryAccessCallback callback) override;
        void SetWriteCallback(Address address, Core::MemoryAccessCallback callback) override;
        void ClearCallbacks(Address address) override;
        
        void Clear() override;
        u32 GetTotalSize() const override;
        bool IsValidAddress(Address address) const override;
        
        // Enhanced banking support with multiple bank controllers
        struct BankController {
            u8 id;
            std::vector<u8*> banks;
            u32 bank_size;
            u8 current_bank = 0;
            Address mapped_address;
            bool enabled = true;
            std::function<void(u8, u8)> switch_callback;
        };
        
        void AddBankController(u8 controller_id, Address base_address, 
                              u32 bank_size, const std::vector<u8*>& banks);
        void SwitchBank(u8 controller_id, u8 bank_number);
        u8 GetCurrentBank(u8 controller_id) const;
        void SetBankSwitchCallback(u8 controller_id, std::function<void(u8, u8)> callback);
        
        // Translation Lookaside Buffer (TLB) management
        bool AddTLBEntry(Address virtual_addr, Address physical_addr, 
                        u32 page_size = DEFAULT_PAGE_SIZE, 
                        MemoryProtection protection = MemoryProtection::NONE);
        void InvalidateTLB();
        void InvalidateTLBEntry(Address virtual_addr);
        TLBEntry* FindTLBEntry(Address virtual_addr);
        void FlushTLB();
        
        // Advanced mirroring with configurable patterns
        struct MirrorPattern {
            Address source_start;
            Address source_end;
            Address mirror_start;
            Address mirror_end;
            u32 repeat_count = 1;
            u32 stride = 0;
            bool bidirectional = false;
        };
        
        void AddMirrorPattern(const MirrorPattern& pattern);
        void RemoveMirrorPattern(Address mirror_start);
        Address ResolveMirroredAddress(Address address) const;
        
        // DMA controller with cycle-accurate timing
        struct DMAChannel {
            u8 id;
            Address source;
            Address destination;
            u32 length;
            s8 source_step = 1;
            s8 dest_step = 1;
            bool active = false;
            bool repeat = false;
            CycleCount transfer_rate = 1;
            std::function<void()> completion_callback;
        };
        
        void SetupDMAChannel(u8 channel_id, Address source, Address dest, 
                           u32 length, CycleCount rate = 1);
        void StartDMA(u8 channel_id);
        void StopDMA(u8 channel_id);
        bool StepDMA(u8 channel_id);
        void SetDMACallback(u8 channel_id, std::function<void()> callback);
        
        // Memory watchpoints for debugging
        void AddWatchpoint(Address start, Address end, MemoryAccessType types,
                          std::function<void(Address, u32, MemoryAccessType)> callback);
        void RemoveWatchpoint(Address start);
        void EnableWatchpoint(Address start, bool enable);
        std::vector<MemoryWatchpoint> GetActiveWatchpoints() const;
        
        // Cache management with multiple levels
        struct CacheLevel {
            u32 size;
            u32 line_size;
            u32 associativity;
            std::vector<std::vector<u32>> cache_data;
            std::vector<std::vector<bool>> valid_bits;
            std::vector<std::vector<Address>> tag_array;
            u64 hits = 0;
            u64 misses = 0;
        };
        
        void EnableCache(bool enable, u32 level = 1);
        void FlushCache(u32 level = 0); // 0 = all levels
        void InvalidateCache(Address address, u32 size = 1, u32 level = 0);
        CacheLevel* GetCacheLevel(u32 level);
        f64 GetCacheHitRatio(u32 level) const;
        
        // Memory prefetching for performance
        void EnablePrefetching(bool enable);
        void SetPrefetchDistance(u32 distance);
        void SetPrefetchPattern(Address base, u32 stride, u32 count);
        
        // Memory compression for large regions
        void EnableCompression(Address start, Address end, bool enable);
        f64 GetCompressionRatio(Address start, Address end) const;
        
        // Performance analysis and statistics
        struct MemoryStatistics {
            u64 total_reads = 0;
            u64 total_writes = 0;
            u64 cache_hits = 0;
            u64 cache_misses = 0;
            u64 tlb_hits = 0;
            u64 tlb_misses = 0;
            u64 bank_switches = 0;
            u64 dma_transfers = 0;
            u64 watchpoint_triggers = 0;
            f64 average_access_time = 0.0;
            std::chrono::nanoseconds total_access_time{0};
        };
        
        MemoryStatistics GetStatistics() const;
        void ResetStatistics();
        
        // Debugging and analysis
        std::string GetMemoryMap() const;
        std::vector<u8> DumpRegion(Address start, u32 size) const;
        void GenerateMemoryReport(const std::string& filename) const;
        
        // Memory protection and security
        void SetMemoryProtection(Address start, Address end, MemoryProtection protection);
        MemoryProtection GetMemoryProtection(Address address) const;
        bool CheckAccess(Address address, MemoryAccessType access) const;
        
        // Hot-pluggable memory devices
        class IMemoryDevice {
        public:
            virtual ~IMemoryDevice() = default;
            virtual MemoryAccessResult Read(Address address, u32 size) = 0;
            virtual MemoryAccessResult Write(Address address, u32 value, u32 size) = 0;
            virtual void Reset() = 0;
            virtual std::string GetName() const = 0;
        };
        
        void AttachDevice(Address start, Address end, std::shared_ptr<IMemoryDevice> device);
        void DetachDevice(Address start);
        std::shared_ptr<IMemoryDevice> GetDevice(Address address) const;
        
    private:
        // Core memory storage
        u32 address_space_size_;
        std::vector<u8> memory_;
        std::vector<MemoryRegion> regions_;
        
        // Banking system
        std::unordered_map<u8, BankController> bank_controllers_;
        
        // TLB for fast address translation
        std::vector<TLBEntry> tlb_;
        u32 tlb_size_;
        mutable u64 tlb_access_counter_ = 0;
        
        // Mirroring patterns
        std::vector<MirrorPattern> mirror_patterns_;
        
        // DMA channels
        std::unordered_map<u8, DMAChannel> dma_channels_;
        
        // Memory watchpoints
        std::vector<MemoryWatchpoint> watchpoints_;
        
        // Multi-level cache system
        std::vector<CacheLevel> cache_levels_;
        bool cache_enabled_ = true;
        
        // Prefetching system
        bool prefetch_enabled_ = false;
        u32 prefetch_distance_ = 16;
        std::vector<Address> prefetch_queue_;
        std::thread prefetch_thread_;
        std::atomic<bool> prefetch_active_{false};
        
        // Memory compression
        struct CompressionBlock {
            Address start;
            Address end;
            std::vector<u8> compressed_data;
            bool is_compressed;
        };
        std::vector<CompressionBlock> compression_blocks_;
        
        // Attached devices
        struct DeviceMapping {
            Address start;
            Address end;
            std::shared_ptr<IMemoryDevice> device;
        };
        std::vector<DeviceMapping> attached_devices_;
        
        // Callbacks and hooks
        std::unordered_map<Address, Core::MemoryAccessCallback> read_callbacks_;
        std::unordered_map<Address, Core::MemoryAccessCallback> write_callbacks_;
        
        // Performance statistics
        mutable MemoryStatistics stats_;
        mutable std::chrono::high_resolution_clock::time_point last_access_time_;
        
        // Thread safety
        mutable std::shared_mutex memory_mutex_;
        mutable std::atomic<u64> access_counter_{0};
        
        // Helper methods
        Address TranslateAddress(Address virtual_address);
        bool CheckPermissions(Address address, MemoryAccessType access_type) const;
        void TriggerWatchpoints(Address address, u32 value, MemoryAccessType access_type);
        MemoryRegion* FindRegion(Address address);
        const MemoryRegion* FindRegion(Address address) const;
        
        // Cache implementation
        bool CacheLookup(Address address, u32& data, u32 level = 1);
        void CacheStore(Address address, u32 data, u32 level = 1);
        u32 CalculateCacheIndex(Address address, u32 level) const;
        u32 CalculateCacheTag(Address address, u32 level) const;
        
        // Prefetching implementation
        void PrefetchWorker();
        void AddToPrefetchQueue(Address address);
        
        // Compression implementation
        std::vector<u8> CompressData(const std::vector<u8>& data);
        std::vector<u8> DecompressData(const std::vector<u8>& compressed_data);
        CompressionBlock* FindCompressionBlock(Address address);
        
        // Memory access timing
        CycleCount CalculateAccessTiming(Address address, MemoryAccessType access_type, 
                                       bool cache_hit, bool tlb_hit) const;
        void UpdateAccessStatistics(CycleCount cycles, bool cache_hit, bool tlb_hit);
    };
    
    /**
     * @brief ROM memory implementation
     */
    class ROM : public IMemory {
    public:
        explicit ROM(u32 size);
        explicit ROM(const std::vector<u8>& data);
        ~ROM() override = default;
        
        // Load ROM data
        bool LoadFromFile(const std::string& file_path);
        bool LoadFromData(const std::vector<u8>& data);
        
        // IMemory implementation (read-only)
        MemoryAccessResult Read8(Address address) override;
        MemoryAccessResult Read16(Address address) override;
        MemoryAccessResult Read32(Address address) override;
        
        MemoryAccessResult Write8(Address address, u8 value) override;
        MemoryAccessResult Write16(Address address, u16 value) override;
        MemoryAccessResult Write32(Address address, u32 value) override;
        
        bool ReadBlock(Address address, u8* buffer, u32 size) override;
        bool WriteBlock(Address address, const u8* buffer, u32 size) override;
        
        bool MapRegion(const MemoryRegion& region) override { return false; }
        bool UnmapRegion(Address start_address) override { return false; }
        std::vector<MemoryRegion> GetMappedRegions() const override;
        
        void SetReadCallback(Address address, Core::MemoryAccessCallback callback) override {}
        void SetWriteCallback(Address address, Core::MemoryAccessCallback callback) override {}
        void ClearCallbacks(Address address) override {}
        
        void Clear() override;
        u32 GetTotalSize() const override;
        bool IsValidAddress(Address address) const override;
        
        // ROM-specific methods
        const std::vector<u8>& GetData() const { return data_; }
        u32 CalculateChecksum() const;
        
    private:
        std::vector<u8> data_;
        bool write_protected_ = true;
    };
    
    /**
     * @brief RAM memory implementation
     */
    class RAM : public IMemory {
    public:
        explicit RAM(u32 size);
        ~RAM() override = default;
        
        // IMemory implementation
        MemoryAccessResult Read8(Address address) override;
        MemoryAccessResult Read16(Address address) override;
        MemoryAccessResult Read32(Address address) override;
        
        MemoryAccessResult Write8(Address address, u8 value) override;
        MemoryAccessResult Write16(Address address, u16 value) override;
        MemoryAccessResult Write32(Address address, u32 value) override;
        
        bool ReadBlock(Address address, u8* buffer, u32 size) override;
        bool WriteBlock(Address address, const u8* buffer, u32 size) override;
        
        bool MapRegion(const MemoryRegion& region) override { return false; }
        bool UnmapRegion(Address start_address) override { return false; }
        std::vector<MemoryRegion> GetMappedRegions() const override;
        
        void SetReadCallback(Address address, Core::MemoryAccessCallback callback) override {}
        void SetWriteCallback(Address address, Core::MemoryAccessCallback callback) override {}
        void ClearCallbacks(Address address) override {}
        
        void Clear() override;
        u32 GetTotalSize() const override;
        bool IsValidAddress(Address address) const override;
        
        // RAM-specific methods
        void Fill(u8 value);
        std::vector<u8>& GetData() { return data_; }
        const std::vector<u8>& GetData() const { return data_; }
        
    private:
        std::vector<u8> data_;
    };
}
