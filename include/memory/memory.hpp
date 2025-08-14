#pragma once

#include "core/types.hpp"
#include <unordered_map>
#include <vector>
#include <functional>
#include <mutex>
#include <shared_mutex>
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
            CycleCount base = (type == MemoryAccessType::read) ? read_latency : write_latency;
            if (cache_hit) base = std::max(static_cast<CycleCount>(1), base / 2);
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
                case MemoryAccessType::read:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::WRITE_ONLY));
                case MemoryAccessType::write:
                    return !(static_cast<u32>(protection) & static_cast<u32>(MemoryProtection::READ_ONLY));
                case MemoryAccessType::execute:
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
        
        // Memory information
        virtual u32 GetTotalSize() const = 0;
        virtual bool IsValidAddress(Address address) const = 0;
    };

    /**
     * @brief Memory Management Unit with banking, mirroring, and caching
     */
    class MMU : public IMemory {
    public:
        explicit MMU(u32 total_size);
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
        
        u32 GetTotalSize() const override;
        bool IsValidAddress(Address address) const override;
        
        // MMU-specific functionality
        void SetBank(u8 bank_id, Address base_address, u32 size, const u8* data);
        bool SwitchBank(u8 bank_id, Address base_address);
        u8 GetCurrentBank(Address address) const;
        
        void SetMirror(Address source_start, Address source_end, Address dest_start, Address dest_end);
        bool DMATransfer(Address source, Address dest, u32 size);
        
        // Debugging
        void AddWatchpoint(const MemoryWatchpoint& watchpoint);
        void RemoveWatchpoint(Address address);
        std::vector<MemoryWatchpoint> GetWatchpoints() const;

    private:
        u32 total_size_;
        std::unique_ptr<IMemory> main_memory_;
        std::vector<MemoryRegion> regions_;
        std::unordered_map<Address, std::unique_ptr<IMemory>> attached_devices_;
        std::vector<MemoryWatchpoint> watchpoints_;
        std::unordered_map<Address, Core::MemoryAccessCallback> read_callbacks_;
        std::unordered_map<Address, Core::MemoryAccessCallback> write_callbacks_;
        
        // Banking support
        struct BankInfo {
            u8 bank_id;
            Address base_address;
            u32 size;
            std::vector<u8> data;
        };
        std::vector<BankInfo> banks_;
        std::unordered_map<Address, u8> current_banks_;
        
        // Mirroring support
        struct MirrorInfo {
            Address source_start, source_end;
            Address dest_start, dest_end;
        };
        std::vector<MirrorInfo> mirrors_;
        
        Address TranslateAddress(Address address) const;
        IMemory* FindDevice(Address address);
        void TriggerWatchpoints(Address address, u32 size, MemoryAccessType type);
        
        mutable std::mutex access_mutex_;

        // Statistics tracking
        struct MemoryStatistics {
            std::atomic<u64> total_reads{0};
            std::atomic<u64> total_writes{0};
            std::atomic<u64> cache_hits{0};
            std::atomic<u64> cache_misses{0};
            std::atomic<u64> tlb_hits{0};
            std::atomic<u64> tlb_misses{0};
            std::atomic<u64> page_faults{0};
            std::atomic<CycleCount> total_access_cycles{0};
            
            // Custom copy constructor for atomic members
            MemoryStatistics() = default;
            MemoryStatistics(const MemoryStatistics& other) 
                : total_reads(other.total_reads.load())
                , total_writes(other.total_writes.load())
                , cache_hits(other.cache_hits.load())
                , cache_misses(other.cache_misses.load())
                , tlb_hits(other.tlb_hits.load())
                , tlb_misses(other.tlb_misses.load())
                , page_faults(other.page_faults.load())
                , total_access_cycles(other.total_access_cycles.load()) {}
            
            MemoryStatistics& operator=(const MemoryStatistics& other) {
                total_reads.store(other.total_reads.load());
                total_writes.store(other.total_writes.load());
                cache_hits.store(other.cache_hits.load());
                cache_misses.store(other.cache_misses.load());
                tlb_hits.store(other.tlb_hits.load());
                tlb_misses.store(other.tlb_misses.load());
                page_faults.store(other.page_faults.load());
                total_access_cycles.store(other.total_access_cycles.load());
                return *this;
            }
            
            f64 GetHitRatio() const {
                u64 total = cache_hits.load() + cache_misses.load();
                return total > 0 ? static_cast<f64>(cache_hits.load()) / static_cast<f64>(total) : 0.0;
            }
            
            f64 GetAverageAccessTime() const {
                u64 total = total_reads.load() + total_writes.load();
                return total > 0 ? static_cast<f64>(total_access_cycles.load()) / static_cast<f64>(total) : 0.0;
            }
        } stats_;

        // Device interface for components that need memory access
        class IMemoryDevice {
        public:
            virtual ~IMemoryDevice() = default;
            virtual MemoryAccessResult Read(Address address, u32 size) = 0;
            virtual MemoryAccessResult Write(Address address, u32 value, u32 size) = 0;
            virtual bool Initialize() = 0;
            virtual void Reset() = 0;
            virtual std::string GetDeviceName() const = 0;
        };

    public:
        // Performance and statistics
        MemoryStatistics GetStatistics() const { return stats_; }
        void ResetStatistics();
        
        // Memory device management
        void AttachDevice(Address base_address, std::unique_ptr<IMemoryDevice> device);
        void DetachDevice(Address base_address);
        
        // Advanced features
        void EnablePrefetching(bool enable);
        void SetCacheSize(u32 size_kb);
        void FlushCache();
        
        // Save/restore state
        bool SaveState(std::vector<u8>& state) const;
        bool LoadState(const std::vector<u8>& state);
        
        // Memory compression for save states
        bool CompressMemory(std::vector<u8>& compressed) const;
        bool DecompressMemory(const std::vector<u8>& compressed);
        
        // Thread safety
        void EnableThreadSafety(bool enable);
        
        // Memory layout analysis
        std::vector<std::pair<Address, std::string>> AnalyzeMemoryLayout() const;
        void PrintMemoryMap() const;
        
        // Performance profiling
        void EnablePerformanceProfiling(bool enable);
        struct ProfilingData {
            std::unordered_map<Address, u64> access_counts;
            std::unordered_map<Address, f64> average_access_times;
            std::vector<std::pair<Address, u64>> hotspots;
        };
        ProfilingData GetProfilingData() const;
        
    private:
        // Thread safety
        mutable std::shared_mutex rw_mutex_;
        bool thread_safety_enabled_ = false;
        
        // Performance profiling
        bool profiling_enabled_ = false;
        mutable std::unordered_map<Address, u64> access_profile_;
        mutable std::unordered_map<Address, CycleCount> timing_profile_;
        
        // Prefetching
        bool prefetching_enabled_ = false;
        mutable std::thread prefetch_thread_;
        mutable std::condition_variable prefetch_cv_;
        mutable std::mutex prefetch_mutex_;
        mutable bool stop_prefetching_ = false;
        
        void PrefetchWorker();
        void UpdateAccessProfile(Address address, CycleCount cycles) const;
    };

    /**
     * @brief ROM (Read-Only Memory) implementation
     */
    class ROM : public IMemory {
    public:
        explicit ROM(const std::vector<u8>& data);
        explicit ROM(std::vector<u8>&& data);
        ~ROM() override = default;
        
        // IMemory implementation
        MemoryAccessResult Read8(Address address) override;
        MemoryAccessResult Read16(Address address) override;
        MemoryAccessResult Read32(Address address) override;
        
        MemoryAccessResult Write8(Address address, u8 value) override;
        MemoryAccessResult Write16(Address address, u16 value) override;
        MemoryAccessResult Write32(Address address, u32 value) override;
        
        bool ReadBlock(Address address, u8* buffer, u32 size) override;
        bool WriteBlock(Address address, const u8* buffer, u32 size) override;
        
        bool MapRegion([[maybe_unused]] const MemoryRegion& region) override { return false; }
        bool UnmapRegion([[maybe_unused]] Address start_address) override { return false; }
        std::vector<MemoryRegion> GetMappedRegions() const override { return {}; }
        
        void SetReadCallback([[maybe_unused]] Address address, [[maybe_unused]] Core::MemoryAccessCallback callback) override {}
        void SetWriteCallback([[maybe_unused]] Address address, [[maybe_unused]] Core::MemoryAccessCallback callback) override {}
        void ClearCallbacks([[maybe_unused]] Address address) override {}
        
        u32 GetTotalSize() const override;
        bool IsValidAddress(Address address) const override;
        
        // ROM-specific
        const std::vector<u8>& GetData() const { return data_; }
        
    private:
        std::vector<u8> data_;
    };

    /**
     * @brief RAM (Random Access Memory) implementation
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
        
        bool MapRegion([[maybe_unused]] const MemoryRegion& region) override { return false; }
        bool UnmapRegion([[maybe_unused]] Address start_address) override { return false; }
        std::vector<MemoryRegion> GetMappedRegions() const override { return {}; }
        
        void SetReadCallback([[maybe_unused]] Address address, [[maybe_unused]] Core::MemoryAccessCallback callback) override {}
        void SetWriteCallback([[maybe_unused]] Address address, [[maybe_unused]] Core::MemoryAccessCallback callback) override {}
        void ClearCallbacks([[maybe_unused]] Address address) override {}
        
        u32 GetTotalSize() const override;
        bool IsValidAddress(Address address) const override;
        
        // RAM-specific
        void Fill(u8 value);
        std::vector<u8>& GetData() { return data_; }
        const std::vector<u8>& GetData() const { return data_; }
        
    private:
        std::vector<u8> data_;
    };
}
