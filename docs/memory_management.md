# Memory Management Architecture

## Overview

The Universal Gaming Hardware Emulator implements a sophisticated memory management system that accurately emulates the complex memory architectures found in retro gaming systems. This includes support for memory banking, mirroring, mappers, DMA controllers, and various memory protection mechanisms.

## Memory Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    Memory Management Unit                    │
├─────────────────────────────────────────────────────────────┤
│  Physical Memory → Memory Mapping → Virtual Address Space   │
│       ↓                 ↓                    ↓               │
│   ROM/RAM/PPU      Bank Switching      CPU Address Space    │
│   Hardware         Memory Mirrors      Memory Protection    │
└─────────────────────────────────────────────────────────────┘
```

### Core Memory Interfaces

```cpp
// Base memory interface
class IMemory {
public:
    virtual Core::u8 Read8(Core::Address address) = 0;
    virtual Core::u16 Read16(Core::Address address) = 0;
    virtual Core::u32 Read32(Core::Address address) = 0;
    
    virtual void Write8(Core::Address address, Core::u8 value) = 0;
    virtual void Write16(Core::Address address, Core::u16 value) = 0;
    virtual void Write32(Core::Address address, Core::u32 value) = 0;
    
    virtual bool IsValidAddress(Core::Address address) const = 0;
    virtual void Reset() = 0;
};

// Extended memory interface with banking support
class IBankableMemory : public IMemory {
public:
    virtual void SetBank(Core::u8 bank_id, Core::u8 bank_number) = 0;
    virtual Core::u8 GetBank(Core::u8 bank_id) const = 0;
    virtual Core::u32 GetBankSize(Core::u8 bank_id) const = 0;
    virtual Core::u32 GetBankCount() const = 0;
};
```

## Memory Management Unit (MMU)

### Core MMU Implementation

The MMU provides address translation, memory protection, and bank switching:

```cpp
class MMU : public IBankableMemory {
public:
    MMU(Core::u32 address_space_size);
    
    // Memory operations
    Core::u8 Read8(Core::Address address) override;
    void Write8(Core::Address address, Core::u8 value) override;
    
    // Memory mapping
    void MapMemoryRegion(Core::Address start, Core::Address end, 
                        std::shared_ptr<IMemory> memory, 
                        MemoryAttributes attributes = MemoryAttributes::READ_WRITE);
    
    void UnmapMemoryRegion(Core::Address start, Core::Address end);
    
    // Bank switching
    void SetBank(Core::u8 bank_id, Core::u8 bank_number) override;
    
    // Memory mirroring
    void AddMirror(Core::Address source_start, Core::Address source_end,
                   Core::Address mirror_start, Core::Address mirror_end);
    
    // DMA support
    void PerformDMA(const DMATransfer& transfer);
    
private:
    struct MemoryRegion {
        Core::Address start;
        Core::Address end;
        std::shared_ptr<IMemory> memory;
        MemoryAttributes attributes;
        Core::u32 offset;
        bool is_mirrored;
        Core::Address mirror_base;
        Core::u32 mirror_size;
    };
    
    Core::Address TranslateAddress(Core::Address virtual_address);
    MemoryRegion* FindMemoryRegion(Core::Address address);
    
    std::vector<MemoryRegion> memory_regions_;
    std::unordered_map<Core::u8, BankInfo> banks_;
    Core::u32 address_space_size_;
    
    // Caching for performance
    mutable std::unordered_map<Core::Address, MemoryRegion*> region_cache_;
    mutable Core::u64 cache_hits_ = 0;
    mutable Core::u64 cache_misses_ = 0;
};
```

### Address Translation

```cpp
Core::Address MMU::TranslateAddress(Core::Address virtual_address) {
    // Check cache first
    auto cache_it = region_cache_.find(virtual_address);
    if (cache_it != region_cache_.end()) {
        cache_hits_++;
        auto region = cache_it->second;
        return (virtual_address - region->start) + region->offset;
    }
    
    cache_misses_++;
    
    // Find appropriate memory region
    auto region = FindMemoryRegion(virtual_address);
    if (!region) {
        throw std::runtime_error("Invalid memory address: 0x" + 
                                std::to_string(virtual_address));
    }
    
    // Handle memory mirroring
    Core::Address physical_address = virtual_address - region->start + region->offset;
    if (region->is_mirrored) {
        Core::u32 mirror_offset = (virtual_address - region->start) % region->mirror_size;
        physical_address = region->mirror_base + mirror_offset;
    }
    
    // Cache the result
    region_cache_[virtual_address] = region;
    
    return physical_address;
}
```

### Memory Protection

```cpp
enum class MemoryAttributes : Core::u32 {
    NONE = 0,
    READ = 1 << 0,
    WRITE = 1 << 1,
    EXECUTE = 1 << 2,
    READ_WRITE = READ | WRITE,
    READ_EXECUTE = READ | EXECUTE,
    ALL = READ | WRITE | EXECUTE,
    
    // Special attributes
    CACHEABLE = 1 << 8,
    MIRRORED = 1 << 9,
    BANKED = 1 << 10,
    DMA_ACCESSIBLE = 1 << 11
};

bool MMU::CheckAccess(Core::Address address, MemoryAccess access_type) {
    auto region = FindMemoryRegion(address);
    if (!region) {
        return false;
    }
    
    switch (access_type) {
        case MemoryAccess::READ:
            return (region->attributes & MemoryAttributes::READ) != MemoryAttributes::NONE;
        case MemoryAccess::WRITE:
            return (region->attributes & MemoryAttributes::WRITE) != MemoryAttributes::NONE;
        case MemoryAccess::EXECUTE:
            return (region->attributes & MemoryAttributes::EXECUTE) != MemoryAttributes::NONE;
    }
    
    return false;
}
```

## ROM Memory Implementation

### ROM Base Class

```cpp
class ROM : public IMemory {
public:
    ROM(const std::vector<Core::u8>& data, Core::u32 size);
    ROM(const std::string& filename);
    
    // Read operations
    Core::u8 Read8(Core::Address address) override;
    Core::u16 Read16(Core::Address address) override;
    Core::u32 Read32(Core::Address address) override;
    
    // Write operations (no-op for ROM)
    void Write8(Core::Address address, Core::u8 value) override {
        // ROM is read-only, ignore writes
    }
    
    void Write16(Core::Address address, Core::u16 value) override {
        // ROM is read-only, ignore writes
    }
    
    void Write32(Core::Address address, Core::u32 value) override {
        // ROM is read-only, ignore writes
    }
    
    // Utility functions
    bool IsValidAddress(Core::Address address) const override;
    Core::u32 GetSize() const { return size_; }
    const Core::u8* GetData() const { return data_.data(); }
    
    // Checksum calculation
    Core::u32 CalculateChecksum() const;
    bool VerifyChecksum(Core::u32 expected_checksum) const;
    
protected:
    std::vector<Core::u8> data_;
    Core::u32 size_;
    Core::u32 checksum_;
};
```

### Banked ROM Implementation

Support for memory mappers with multiple ROM banks:

```cpp
class BankedROM : public ROM, public IBankableMemory {
public:
    BankedROM(const std::vector<Core::u8>& data, Core::u32 bank_size);
    
    // Bank switching
    void SetBank(Core::u8 bank_id, Core::u8 bank_number) override;
    Core::u8 GetBank(Core::u8 bank_id) const override;
    Core::u32 GetBankSize(Core::u8 bank_id) const override;
    Core::u32 GetBankCount() const override;
    
    // Memory access with banking
    Core::u8 Read8(Core::Address address) override;
    Core::u16 Read16(Core::Address address) override;
    Core::u32 Read32(Core::Address address) override;
    
private:
    struct BankConfiguration {
        Core::u8 current_bank = 0;
        Core::u32 bank_size = 0;
        Core::u32 bank_count = 0;
        Core::Address base_address = 0;
    };
    
    Core::Address CalculateBankedAddress(Core::Address address);
    
    std::unordered_map<Core::u8, BankConfiguration> bank_configs_;
    Core::u32 bank_size_;
    Core::u32 total_banks_;
};

Core::u8 BankedROM::Read8(Core::Address address) {
    Core::Address banked_address = CalculateBankedAddress(address);
    
    if (banked_address >= data_.size()) {
        return 0xFF; // Return open bus value
    }
    
    return data_[banked_address];
}

Core::Address BankedROM::CalculateBankedAddress(Core::Address address) {
    // Determine which bank this address belongs to
    Core::u8 bank_id = static_cast<Core::u8>(address / bank_size_);
    Core::Address offset = address % bank_size_;
    
    auto bank_it = bank_configs_.find(bank_id);
    if (bank_it == bank_configs_.end()) {
        // Use bank 0 as default
        return offset;
    }
    
    Core::u8 current_bank = bank_it->second.current_bank;
    return (current_bank * bank_size_) + offset;
}
```

## RAM Memory Implementation

### Basic RAM

```cpp
class RAM : public IMemory {
public:
    RAM(Core::u32 size);
    
    // Memory operations
    Core::u8 Read8(Core::Address address) override;
    Core::u16 Read16(Core::Address address) override;
    Core::u32 Read32(Core::Address address) override;
    
    void Write8(Core::Address address, Core::u8 value) override;
    void Write16(Core::Address address, Core::u16 value) override;
    void Write32(Core::Address address, Core::u32 value) override;
    
    // Utility functions
    bool IsValidAddress(Core::Address address) const override;
    void Reset() override;
    void Clear();
    
    // Debug support
    void FillPattern(Core::u8 pattern);
    void FillRandom();
    
protected:
    std::vector<Core::u8> data_;
    Core::u32 size_;
    mutable std::mutex access_mutex_;
};

void RAM::Write8(Core::Address address, Core::u8 value) {
    if (!IsValidAddress(address)) {
        return; // Ignore invalid writes
    }
    
    std::lock_guard<std::mutex> lock(access_mutex_);
    data_[address] = value;
}

Core::u8 RAM::Read8(Core::Address address) {
    if (!IsValidAddress(address)) {
        return 0x00; // Return zero for invalid reads
    }
    
    std::lock_guard<std::mutex> lock(access_mutex_);
    return data_[address];
}
```

### Battery-Backed RAM

SRAM with battery backup simulation:

```cpp
class BatteryBackedRAM : public RAM {
public:
    BatteryBackedRAM(Core::u32 size, const std::string& save_file);
    ~BatteryBackedRAM();
    
    // Save/load functionality
    bool SaveToFile();
    bool LoadFromFile();
    
    // Auto-save on write
    void Write8(Core::Address address, Core::u8 value) override;
    
private:
    std::string save_file_;
    bool auto_save_;
    mutable std::chrono::steady_clock::time_point last_write_time_;
    
    void TriggerAutoSave();
};

void BatteryBackedRAM::Write8(Core::Address address, Core::u8 value) {
    RAM::Write8(address, value);
    
    if (auto_save_) {
        last_write_time_ = std::chrono::steady_clock::now();
        TriggerAutoSave();
    }
}

void BatteryBackedRAM::TriggerAutoSave() {
    // Debounce writes to avoid excessive file I/O
    static std::thread save_thread;
    static std::atomic<bool> save_pending{false};
    
    if (!save_pending.exchange(true)) {
        save_thread = std::thread([this]() {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            SaveToFile();
            save_pending = false;
        });
        save_thread.detach();
    }
}
```

## Memory Banking Systems

### NES Memory Banking (MMC Mappers)

```cpp
class NESMapper : public IBankableMemory {
public:
    virtual void WritePRG(Core::Address address, Core::u8 value) = 0;
    virtual void WriteCHR(Core::Address address, Core::u8 value) = 0;
    virtual Core::u8 ReadPRG(Core::Address address) = 0;
    virtual Core::u8 ReadCHR(Core::Address address) = 0;
    
    virtual void Reset() = 0;
    virtual void OnScanline() {}
    virtual void OnCPUCycle() {}
};

// MMC1 Mapper implementation
class MMC1Mapper : public NESMapper {
public:
    MMC1Mapper(std::shared_ptr<ROM> prg_rom, std::shared_ptr<ROM> chr_rom);
    
    void WritePRG(Core::Address address, Core::u8 value) override;
    Core::u8 ReadPRG(Core::Address address) override;
    
    void SetBank(Core::u8 bank_id, Core::u8 bank_number) override;
    
private:
    struct MMC1Control {
        bool prg_rom_bank_mode = false;
        bool chr_rom_bank_mode = false;
        bool mirroring_mode = false;
    };
    
    void WriteControl(Core::u8 value);
    void WriteCHRBank0(Core::u8 value);
    void WriteCHRBank1(Core::u8 value);
    void WritePRGBank(Core::u8 value);
    
    MMC1Control control_;
    Core::u8 shift_register_ = 0;
    Core::u8 shift_count_ = 0;
    Core::u8 prg_bank_ = 0;
    Core::u8 chr_bank0_ = 0;
    Core::u8 chr_bank1_ = 0;
    
    std::shared_ptr<ROM> prg_rom_;
    std::shared_ptr<ROM> chr_rom_;
};

void MMC1Mapper::WritePRG(Core::Address address, Core::u8 value) {
    if (value & 0x80) {
        // Reset shift register
        shift_register_ = 0;
        shift_count_ = 0;
        control_.prg_rom_bank_mode = true;
        return;
    }
    
    // Shift value into register
    shift_register_ = (shift_register_ >> 1) | ((value & 1) << 4);
    shift_count_++;
    
    if (shift_count_ == 5) {
        // Write complete, update appropriate register
        switch ((address >> 13) & 3) {
            case 0: WriteControl(shift_register_); break;
            case 1: WriteCHRBank0(shift_register_); break;
            case 2: WriteCHRBank1(shift_register_); break;
            case 3: WritePRGBank(shift_register_); break;
        }
        
        shift_register_ = 0;
        shift_count_ = 0;
    }
}
```

### Game Boy Memory Banking (MBC)

```cpp
class GameBoyMBC : public IBankableMemory {
public:
    virtual void WriteROMBank(Core::Address address, Core::u8 value) = 0;
    virtual void WriteRAMBank(Core::Address address, Core::u8 value) = 0;
    virtual Core::u8 ReadROM(Core::Address address) = 0;
    virtual Core::u8 ReadRAM(Core::Address address) = 0;
};

// MBC1 implementation
class MBC1 : public GameBoyMBC {
public:
    MBC1(std::shared_ptr<ROM> rom, std::shared_ptr<BatteryBackedRAM> ram);
    
    void WriteROMBank(Core::Address address, Core::u8 value) override;
    Core::u8 ReadROM(Core::Address address) override;
    
    void SetBank(Core::u8 bank_id, Core::u8 bank_number) override;
    
private:
    Core::u8 rom_bank_ = 1;
    Core::u8 ram_bank_ = 0;
    bool ram_enabled_ = false;
    bool banking_mode_ = false; // false = ROM, true = RAM
    
    Core::u32 CalculateROMAddress(Core::Address address);
    Core::u32 CalculateRAMAddress(Core::Address address);
    
    std::shared_ptr<ROM> rom_;
    std::shared_ptr<BatteryBackedRAM> ram_;
};

Core::u8 MBC1::ReadROM(Core::Address address) {
    Core::u32 physical_address = CalculateROMAddress(address);
    return rom_->Read8(physical_address);
}

Core::u32 MBC1::CalculateROMAddress(Core::Address address) {
    if (address < 0x4000) {
        // Bank 0 (fixed)
        if (banking_mode_ && rom_bank_ >= 0x20) {
            // In RAM banking mode, high bits affect bank 0
            Core::u8 bank0 = (rom_bank_ & 0xE0);
            return bank0 * 0x4000 + address;
        }
        return address;
    } else {
        // Switchable bank
        Core::u8 bank = rom_bank_;
        if (bank == 0) bank = 1; // Bank 0 cannot be selected
        return bank * 0x4000 + (address - 0x4000);
    }
}
```

## DMA Controller

### Generic DMA Implementation

```cpp
struct DMATransfer {
    Core::Address source_address;
    Core::Address dest_address;
    Core::u16 length;
    Core::u8 source_increment; // -1, 0, or 1
    Core::u8 dest_increment;   // -1, 0, or 1
    bool byte_transfer;        // true = 8-bit, false = 16-bit
    Core::u8 priority;
};

class DMAController {
public:
    void QueueTransfer(const DMATransfer& transfer);
    void ExecuteTransfers();
    
    // For cycle-accurate emulation
    bool StepTransfer();
    bool IsTransferActive() const;
    
    void Reset();
    
private:
    struct ActiveTransfer {
        DMATransfer config;
        Core::u16 bytes_remaining;
        Core::Address current_source;
        Core::Address current_dest;
    };
    
    std::queue<DMATransfer> pending_transfers_;
    std::optional<ActiveTransfer> active_transfer_;
    IMemory* memory_;
};

bool DMAController::StepTransfer() {
    if (!active_transfer_) {
        if (pending_transfers_.empty()) {
            return false; // No transfers to process
        }
        
        // Start next transfer
        auto transfer = pending_transfers_.front();
        pending_transfers_.pop();
        
        active_transfer_ = ActiveTransfer{
            transfer,
            transfer.length,
            transfer.source_address,
            transfer.dest_address
        };
    }
    
    auto& transfer = active_transfer_.value();
    
    // Perform one unit of transfer
    if (transfer.config.byte_transfer) {
        Core::u8 value = memory_->Read8(transfer.current_source);
        memory_->Write8(transfer.current_dest, value);
        transfer.bytes_remaining--;
    } else {
        Core::u16 value = memory_->Read16(transfer.current_source);
        memory_->Write16(transfer.current_dest, value);
        transfer.bytes_remaining -= 2;
    }
    
    // Update addresses
    transfer.current_source += transfer.config.source_increment;
    transfer.current_dest += transfer.config.dest_increment;
    
    // Check if transfer is complete
    if (transfer.bytes_remaining == 0) {
        active_transfer_.reset();
        return false; // Transfer complete
    }
    
    return true; // Transfer continues
}
```

### PPU DMA (NES OAM DMA)

```cpp
class PPUDMA {
public:
    PPUDMA(IMemory* cpu_memory, IMemory* ppu_memory);
    
    void StartOAMDMA(Core::u8 page);
    bool Step(); // Returns true if DMA is still active
    
    bool IsActive() const { return cycles_remaining_ > 0; }
    Core::u16 GetCyclesRemaining() const { return cycles_remaining_; }
    
private:
    IMemory* cpu_memory_;
    IMemory* ppu_memory_;
    
    Core::u16 cycles_remaining_ = 0;
    Core::Address source_address_ = 0;
    Core::u8 byte_index_ = 0;
    
    static constexpr Core::u16 OAM_DMA_CYCLES = 513; // 512 + 1 dummy cycle
    static constexpr Core::Address OAM_BASE = 0x2004;
};

void PPUDMA::StartOAMDMA(Core::u8 page) {
    source_address_ = static_cast<Core::Address>(page) << 8;
    cycles_remaining_ = OAM_DMA_CYCLES;
    byte_index_ = 0;
}

bool PPUDMA::Step() {
    if (cycles_remaining_ == 0) {
        return false;
    }
    
    cycles_remaining_--;
    
    // First cycle is a dummy cycle
    if (cycles_remaining_ == OAM_DMA_CYCLES - 1) {
        return true;
    }
    
    // Transfer one byte per cycle
    if (byte_index_ < 256) {
        Core::u8 value = cpu_memory_->Read8(source_address_ + byte_index_);
        ppu_memory_->Write8(OAM_BASE, value);
        byte_index_++;
    }
    
    return cycles_remaining_ > 0;
}
```

## Memory Mirroring

### Configurable Mirroring System

```cpp
class MirroringManager {
public:
    void AddMirror(Core::Address source_start, Core::Address source_end,
                   Core::Address mirror_start, Core::Address mirror_end);
    
    void RemoveMirror(Core::Address mirror_start);
    
    Core::Address ResolveMirror(Core::Address address);
    
    // Common mirroring patterns
    void SetupNTSCMirroring(); // NES NTSC mirroring
    void SetupPALMirroring();  // NES PAL mirroring
    void SetupVerticalMirroring();
    void SetupHorizontalMirroring();
    void SetupFourScreenMirroring();
    
private:
    struct MirrorRegion {
        Core::Address source_start;
        Core::Address source_end;
        Core::Address mirror_start;
        Core::Address mirror_end;
        Core::u32 mirror_size;
    };
    
    std::vector<MirrorRegion> mirrors_;
};

Core::Address MirroringManager::ResolveMirror(Core::Address address) {
    for (const auto& mirror : mirrors_) {
        if (address >= mirror.mirror_start && address <= mirror.mirror_end) {
            Core::u32 offset = (address - mirror.mirror_start) % mirror.mirror_size;
            return mirror.source_start + offset;
        }
    }
    
    return address; // No mirroring
}

void MirroringManager::SetupVerticalMirroring() {
    // Nametable mirroring: $2000-$23FF mirrors $2800-$2BFF
    //                      $2400-$27FF mirrors $2C00-$2FFF
    AddMirror(0x2000, 0x23FF, 0x2800, 0x2BFF);
    AddMirror(0x2400, 0x27FF, 0x2C00, 0x2FFF);
}

void MirroringManager::SetupHorizontalMirroring() {
    // Nametable mirroring: $2000-$23FF mirrors $2400-$27FF
    //                      $2800-$2BFF mirrors $2C00-$2FFF
    AddMirror(0x2000, 0x23FF, 0x2400, 0x27FF);
    AddMirror(0x2800, 0x2BFF, 0x2C00, 0x2FFF);
}
```

## Performance Optimizations

### Memory Access Caching

```cpp
class CachedMemory : public IMemory {
public:
    CachedMemory(std::shared_ptr<IMemory> underlying_memory, Core::u32 cache_size = 1024);
    
    Core::u8 Read8(Core::Address address) override;
    void Write8(Core::Address address, Core::u8 value) override;
    
    // Cache management
    void FlushCache();
    void InvalidateCache(Core::Address address);
    
    // Statistics
    Core::f64 GetCacheHitRatio() const;
    void ResetStatistics();
    
private:
    struct CacheEntry {
        Core::Address address;
        Core::u8 value;
        bool valid;
        Core::u64 last_access;
    };
    
    std::shared_ptr<IMemory> underlying_memory_;
    std::vector<CacheEntry> cache_;
    Core::u32 cache_size_;
    Core::u64 access_counter_;
    
    // Statistics
    mutable Core::u64 cache_hits_ = 0;
    mutable Core::u64 cache_misses_ = 0;
    
    Core::u32 CalculateCacheIndex(Core::Address address) const;
};

Core::u8 CachedMemory::Read8(Core::Address address) {
    access_counter_++;
    Core::u32 cache_index = CalculateCacheIndex(address);
    auto& entry = cache_[cache_index];
    
    if (entry.valid && entry.address == address) {
        // Cache hit
        entry.last_access = access_counter_;
        cache_hits_++;
        return entry.value;
    }
    
    // Cache miss
    cache_misses_++;
    Core::u8 value = underlying_memory_->Read8(address);
    
    // Update cache
    entry.address = address;
    entry.value = value;
    entry.valid = true;
    entry.last_access = access_counter_;
    
    return value;
}
```

### Prefetching System

```cpp
class PrefetchingMemory : public IMemory {
public:
    PrefetchingMemory(std::shared_ptr<IMemory> underlying_memory);
    
    Core::u8 Read8(Core::Address address) override;
    
    void SetPrefetchDistance(Core::u32 distance) { prefetch_distance_ = distance; }
    void EnableSequentialPrefetch(bool enable) { sequential_prefetch_ = enable; }
    
private:
    void PrefetchSequential(Core::Address start_address);
    void PrefetchPattern(Core::Address address);
    
    std::shared_ptr<IMemory> underlying_memory_;
    std::unordered_map<Core::Address, Core::u8> prefetch_buffer_;
    
    Core::u32 prefetch_distance_ = 16;
    bool sequential_prefetch_ = true;
    Core::Address last_access_ = 0;
    
    std::thread prefetch_thread_;
    std::atomic<bool> prefetch_active_{false};
};
```

## Memory Analysis and Debugging

### Memory Monitor

```cpp
class MemoryMonitor : public IMemory {
public:
    MemoryMonitor(std::shared_ptr<IMemory> underlying_memory);
    
    // Monitoring
    void SetBreakpoint(Core::Address address, BreakpointType type);
    void ClearBreakpoint(Core::Address address);
    
    void StartRecording();
    void StopRecording();
    std::vector<MemoryAccess> GetAccessHistory() const;
    
    // Statistics
    MemoryStatistics GetStatistics() const;
    
private:
    struct MemoryAccess {
        Core::Address address;
        Core::u8 value;
        AccessType type;
        std::chrono::high_resolution_clock::time_point timestamp;
        Core::u32 instruction_count;
    };
    
    struct Breakpoint {
        Core::Address address;
        BreakpointType type;
        bool enabled;
        std::function<void(const MemoryAccess&)> callback;
    };
    
    std::shared_ptr<IMemory> underlying_memory_;
    std::vector<MemoryAccess> access_history_;
    std::unordered_map<Core::Address, Breakpoint> breakpoints_;
    
    bool recording_ = false;
    Core::u32 instruction_count_ = 0;
    
    void RecordAccess(Core::Address address, Core::u8 value, AccessType type);
    void CheckBreakpoint(Core::Address address, AccessType type);
};
```

## Integration Examples

### Complete NES Memory System

```cpp
class NESMemorySystem : public IMemory {
public:
    NESMemorySystem(std::shared_ptr<ROM> prg_rom, std::shared_ptr<ROM> chr_rom);
    
    Core::u8 Read8(Core::Address address) override;
    void Write8(Core::Address address, Core::u8 value) override;
    
    // System-specific access
    Core::u8 ReadPPU(Core::Address address);
    void WritePPU(Core::Address address, Core::u8 value);
    
    void Reset() override;
    
private:
    // Memory components
    std::shared_ptr<RAM> internal_ram_;           // $0000-$07FF
    std::shared_ptr<RAM> ppu_registers_;          // $2000-$2007
    std::shared_ptr<RAM> apu_io_registers_;       // $4000-$4017
    std::shared_ptr<NESMapper> mapper_;           // $4020-$FFFF
    
    // PPU memory
    std::shared_ptr<RAM> vram_;                   // $2000-$2FFF
    std::shared_ptr<RAM> palette_ram_;            // $3F00-$3F1F
    
    // DMA
    std::unique_ptr<PPUDMA> ppu_dma_;
    
    // Mirroring
    std::unique_ptr<MirroringManager> mirroring_;
};

Core::u8 NESMemorySystem::Read8(Core::Address address) {
    // Handle mirroring
    address = mirroring_->ResolveMirror(address);
    
    if (address < 0x2000) {
        // Internal RAM ($0000-$07FF, mirrored to $1FFF)
        return internal_ram_->Read8(address & 0x07FF);
    } else if (address < 0x4000) {
        // PPU registers ($2000-$2007, mirrored to $3FFF)
        return ppu_registers_->Read8(0x2000 + (address & 0x0007));
    } else if (address < 0x4020) {
        // APU and I/O registers
        return apu_io_registers_->Read8(address);
    } else {
        // Cartridge space
        return mapper_->ReadPRG(address);
    }
}
```

The memory management system provides the foundation for accurate emulation of retro gaming hardware, handling the complex memory layouts, banking systems, and hardware quirks that define these classic systems.
