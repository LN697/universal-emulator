#pragma once

#include "core/types.hpp"
#include <unordered_map>
#include <vector>
#include <functional>
#include <mutex>

namespace Emulator::Memory {
    /**
     * @brief Memory region descriptor
     */
    struct MemoryRegion {
        Address start_address;
        Address end_address;
        u32 size;
        bool readable = true;
        bool writable = true;
        bool executable = false;
        std::string name;
        
        MemoryRegion(Address start, u32 region_size, const std::string& region_name)
            : start_address(start), end_address(start + region_size - 1), 
              size(region_size), name(region_name) {}
              
        bool Contains(Address address) const {
            return address >= start_address && address <= end_address;
        }
    };
    
    /**
     * @brief Memory access result
     */
    struct MemoryAccessResult {
        bool success = false;
        u8 data = 0;
        CycleCount cycles = 1;
        bool triggered_interrupt = false;
        Core::InterruptType interrupt_type = Core::InterruptType::NONE;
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
     * @brief Memory Management Unit with banking and mirroring support
     */
    class MMU : public IMemory {
    public:
        explicit MMU(u32 address_space_size = 0x10000); // 64KB default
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
        
        // Banking support
        void SetBank(u8 bank_id, Address start_address, u32 size, u8* data);
        void SwitchBank(u8 bank_id, Address mapped_address);
        u8 GetCurrentBank(Address address) const;
        
        // Mirroring support
        void SetMirror(Address source_start, Address source_end, 
                      Address mirror_start, Address mirror_end);
        void RemoveMirror(Address mirror_start);
        
        // DMA support
        bool DMATransfer(Address source, Address destination, u32 size);
        void SetDMACallback(std::function<void(Address, Address, u32)> callback);
        
        // Cache management
        void FlushCache();
        void InvalidateCache(Address address, u32 size = 1);
        
        // Debugging
        std::string GetMemoryMap() const;
        std::vector<u8> DumpRegion(Address start, u32 size) const;
        
    private:
        struct Bank {
            u8 id;
            Address mapped_address;
            u32 size;
            u8* data;
            bool active = false;
        };
        
        struct Mirror {
            Address source_start;
            Address source_end;
            Address mirror_start;
            Address mirror_end;
        };
        
        u32 address_space_size_;
        std::vector<u8> memory_;
        std::vector<MemoryRegion> regions_;
        std::unordered_map<u8, Bank> banks_;
        std::vector<Mirror> mirrors_;
        
        // Callbacks
        std::unordered_map<Address, Core::MemoryAccessCallback> read_callbacks_;
        std::unordered_map<Address, Core::MemoryAccessCallback> write_callbacks_;
        std::function<void(Address, Address, u32)> dma_callback_;
        
        // Performance optimization
        mutable std::mutex memory_mutex_;
        std::unordered_map<Address, u8> cache_;
        bool cache_enabled_ = true;
        
        // Helper methods
        Address ResolveAddress(Address address) const;
        bool CheckPermissions(Address address, Core::MemoryAccessType access_type) const;
        void TriggerCallback(Address address, u8 value, Core::MemoryAccessType access_type);
        MemoryRegion* FindRegion(Address address);
        const MemoryRegion* FindRegion(Address address) const;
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
