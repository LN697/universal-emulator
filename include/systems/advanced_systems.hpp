#pragma once

#include "systems/enhanced_systems.hpp"
#include "memory/advanced_memory.hpp"
#include "cpu/cpu6502.hpp"
#include "cpu/cpu_lr35902.hpp"
#include "core/types.hpp"
#include <memory>
#include <vector>

namespace Emulator::Systems {

    // Enhanced NES System with advanced features
    class AdvancedNESSystem : public EnhancedSystem {
    public:
        AdvancedNESSystem();
        ~AdvancedNESSystem() override = default;

        // System interface
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        void Step(Core::u32 cycles) override;
        
        // Enhanced features
        bool LoadCartridge(const std::vector<Core::u8>& rom_data) override;
        void SetVideoOutput(Core::IVideoOutput* output) override;
        void SetAudioOutput(Core::IAudioOutput* output) override;
        void SetInputDevice(Core::IInputDevice* input) override;
        
        // NES-specific features
        void SetRegion(Region region) { region_ = region; }
        Region GetRegion() const { return region_; }
        
        // Cartridge info
        struct CartridgeInfo {
            u8 mapper_number;
            u8 prg_rom_banks;
            u8 chr_rom_banks;
            bool has_battery;
            bool has_trainer;
            bool four_screen_mode;
            bool vertical_mirroring;
        } cartridge_info_;
        
        // PPU access for debugging
        Core::IPPU* GetPPU() const { return ppu_.get(); }
        Core::IAPU* GetAPU() const { return apu_.get(); }
        
        // Memory mappers
        void SetMapper(std::unique_ptr<IMapper> mapper) { mapper_ = std::move(mapper); }
        IMapper* GetMapper() const { return mapper_.get(); }

    private:
        // System components
        std::unique_ptr<CPU::CPU6502> cpu_;
        std::unique_ptr<Memory::AdvancedMemory> memory_;
        std::unique_ptr<Core::IPPU> ppu_;
        std::unique_ptr<Core::IAPU> apu_;
        std::unique_ptr<IMapper> mapper_;
        
        // NES-specific state
        Region region_;
        Core::u64 master_cycles_;
        
        // Timing constants (NTSC by default)
        static constexpr Core::u32 CPU_CLOCK_NTSC = 1789773;   // ~1.79 MHz
        static constexpr Core::u32 CPU_CLOCK_PAL = 1662607;    // ~1.66 MHz
        static constexpr Core::u32 PPU_CLOCK_DIVIDER = 3;      // PPU runs 3x faster than CPU
        static constexpr Core::u32 APU_CLOCK_DIVIDER = 1;      // APU runs at CPU speed
        
        // Memory layout
        void SetupMemoryMap();
        void HandleDMATransfer(Core::u8 page);
        
        // Component synchronization
        void SyncComponents(Core::u32 cpu_cycles);
        Core::u32 GetClockFrequency() const;
    };

    // Enhanced Game Boy System
    class AdvancedGameBoySystem : public EnhancedSystem {
    public:
        AdvancedGameBoySystem();
        ~AdvancedGameBoySystem() override = default;

        // System interface
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        void Step(Core::u32 cycles) override;
        
        // Enhanced features
        bool LoadCartridge(const std::vector<Core::u8>& rom_data) override;
        void SetVideoOutput(Core::IVideoOutput* output) override;
        void SetAudioOutput(Core::IAudioOutput* output) override;
        void SetInputDevice(Core::IInputDevice* input) override;
        
        // Game Boy specific features
        enum class Model {
            DMG,        // Original Game Boy
            MGB,        // Game Boy Pocket
            CGB,        // Game Boy Color
            AGB         // Game Boy Advance (limited compatibility)
        };
        
        void SetModel(Model model) { model_ = model; }
        Model GetModel() const { return model_; }
        
        // Cartridge info
        struct CartridgeInfo {
            u8 cartridge_type;
            u8 rom_size;
            u8 ram_size;
            bool has_battery;
            bool has_timer;
            bool has_rumble;
            std::string title;
        } cartridge_info_;
        
        // Component access
        CPU::CPULR35902* GetCPU() const { return cpu_.get(); }
        Core::IPPU* GetPPU() const { return ppu_.get(); }
        Core::IAPU* GetAPU() const { return apu_.get(); }
        
        // Serial link for multiplayer
        void ConnectSerialDevice(Core::ISerialDevice* device) { serial_device_ = device; }
        
        // Boot ROM support
        void SetBootROM(const std::vector<Core::u8>& boot_rom) { boot_rom_ = boot_rom; }
        bool IsBootROMEnabled() const { return boot_rom_enabled_; }

    private:
        // System components
        std::unique_ptr<CPU::CPULR35902> cpu_;
        std::unique_ptr<Memory::AdvancedMemory> memory_;
        std::unique_ptr<Core::IPPU> ppu_;
        std::unique_ptr<Core::IAPU> apu_;
        std::unique_ptr<IMapper> mapper_;
        
        // Game Boy specific state
        Model model_;
        Core::u64 master_cycles_;
        bool boot_rom_enabled_;
        std::vector<Core::u8> boot_rom_;
        Core::ISerialDevice* serial_device_;
        
        // Timing constants
        static constexpr Core::u32 CPU_CLOCK = 4194304;  // 4.194 MHz
        static constexpr Core::u32 PPU_CLOCK_DIVIDER = 1; // PPU runs at CPU speed
        static constexpr Core::u32 APU_CLOCK_DIVIDER = 1; // APU runs at CPU speed
        
        // Memory layout
        void SetupMemoryMap();
        void HandleDMATransfer();
        void UpdateTimers(Core::u32 cycles);
        
        // Component synchronization
        void SyncComponents(Core::u32 cpu_cycles);
        
        // Interrupt handling
        void CheckInterrupts();
        void HandleVBlankInterrupt();
        void HandleLCDInterrupt();
        void HandleTimerInterrupt();
        void HandleSerialInterrupt();
        void HandleJoypadInterrupt();
    };

    // Memory mappers for cartridges
    class IMapper {
    public:
        virtual ~IMapper() = default;
        
        virtual bool Initialize(const std::vector<Core::u8>& rom_data) = 0;
        virtual void Reset() = 0;
        
        // Memory access
        virtual Core::u8 ReadPRG(Core::Address addr) = 0;
        virtual void WritePRG(Core::Address addr, Core::u8 value) = 0;
        virtual Core::u8 ReadCHR(Core::Address addr) = 0;
        virtual void WriteCHR(Core::Address addr, Core::u8 value) = 0;
        
        // Mapper-specific features
        virtual void SaveState(std::vector<Core::u8>& state) const = 0;
        virtual bool LoadState(const std::vector<Core::u8>& state) = 0;
        
        // IRQ support for advanced mappers
        virtual bool IsIRQPending() const { return false; }
        virtual void ClearIRQ() {}
        
        // Cycle notification for mappers with timers
        virtual void Step(Core::u32 cycles) {}
    };

    // NROM Mapper (Mapper 0) - No banking
    class MapperNROM : public IMapper {
    public:
        bool Initialize(const std::vector<Core::u8>& rom_data) override;
        void Reset() override;
        
        Core::u8 ReadPRG(Core::Address addr) override;
        void WritePRG(Core::Address addr, Core::u8 value) override;
        Core::u8 ReadCHR(Core::Address addr) override;
        void WriteCHR(Core::Address addr, Core::u8 value) override;
        
        void SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        
    private:
        std::vector<Core::u8> prg_rom_;
        std::vector<Core::u8> chr_rom_;
        std::vector<Core::u8> prg_ram_;
        bool has_chr_ram_;
    };

    // MMC1 Mapper (Mapper 1) - Advanced banking
    class MapperMMC1 : public IMapper {
    public:
        bool Initialize(const std::vector<Core::u8>& rom_data) override;
        void Reset() override;
        
        Core::u8 ReadPRG(Core::Address addr) override;
        void WritePRG(Core::Address addr, Core::u8 value) override;
        Core::u8 ReadCHR(Core::Address addr) override;
        void WriteCHR(Core::Address addr, Core::u8 value) override;
        
        void SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        
    private:
        std::vector<Core::u8> prg_rom_;
        std::vector<Core::u8> chr_rom_;
        std::vector<Core::u8> prg_ram_;
        
        // MMC1 registers
        Core::u8 shift_register_;
        Core::u8 control_;
        Core::u8 chr_bank0_;
        Core::u8 chr_bank1_;
        Core::u8 prg_bank_;
        
        Core::u8 prg_banks_;
        Core::u8 chr_banks_;
        bool has_chr_ram_;
        
        void WriteControl(Core::u8 value);
        void WriteCHRBank0(Core::u8 value);
        void WriteCHRBank1(Core::u8 value);
        void WritePRGBank(Core::u8 value);
        
        Core::u32 GetPRGAddress(Core::Address addr) const;
        Core::u32 GetCHRAddress(Core::Address addr) const;
    };

    // Game Boy MBC1 Mapper
    class MapperMBC1 : public IMapper {
    public:
        bool Initialize(const std::vector<Core::u8>& rom_data) override;
        void Reset() override;
        
        Core::u8 ReadPRG(Core::Address addr) override;
        void WritePRG(Core::Address addr, Core::u8 value) override;
        Core::u8 ReadCHR(Core::Address addr) override;
        void WriteCHR(Core::Address addr, Core::u8 value) override;
        
        void SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        
    private:
        std::vector<Core::u8> rom_data_;
        std::vector<Core::u8> ram_data_;
        
        // MBC1 registers
        bool ram_enable_;
        Core::u8 rom_bank_;
        Core::u8 ram_bank_;
        bool banking_mode_;
        
        Core::u8 rom_banks_;
        Core::u8 ram_banks_;
        
        Core::u32 GetROMAddress(Core::Address addr) const;
        Core::u32 GetRAMAddress(Core::Address addr) const;
    };

    // Factory functions for creating systems
    std::unique_ptr<EnhancedSystem> CreateNESSystem();
    std::unique_ptr<EnhancedSystem> CreateGameBoySystem();
    
    // Factory functions for creating mappers
    std::unique_ptr<IMapper> CreateMapper(Core::u8 mapper_number);
    std::unique_ptr<IMapper> CreateGameBoyMapper(Core::u8 cartridge_type);

} // namespace Emulator::Systems
