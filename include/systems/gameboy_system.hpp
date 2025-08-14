#pragma once

#include "core/component.hpp"
#include "cpu/cpu_core.hpp"
#include "cpu/cpu_lr35902.hpp"
#include "memory/memory.hpp"
#include "ppu/ppu.hpp"
#include "apu/apu.hpp"

namespace Emulator::Systems::GameBoy {
    /**
     * @brief Game Boy CPU flags (Sharp LR35902)
     */
    enum class CPUFlags : Core::u8 {
        CARRY = 0x10,
        HALF_CARRY = 0x20,
        SUBTRACT = 0x40,
        ZERO = 0x80
    };
    
    /**
     * @brief Sharp LR35902 CPU (Game Boy CPU)
     */
    class LR35902 : public CPU::GenericCPU<Core::u16, 8, Core::u8> {
    public:
        explicit LR35902(Memory::IMemory* memory);
        virtual ~LR35902() = default;
        
        // Register indices (16-bit pairs and 8-bit individual)
        enum Registers : size_t {
            BC = 0,     // B and C register pair
            DE = 1,     // D and E register pair
            HL = 2,     // H and L register pair
            AF = 3,     // A (accumulator) and F (flags) pair
            SP = 4,     // Stack pointer
            PC_REG = 5, // Program counter (for register access)
            TEMP1 = 6,  // Temporary registers for internal use
            TEMP2 = 7
        };
        
        // 8-bit register access
        Core::u8 GetA() const { return static_cast<Core::u8>(registers_[AF] >> 8); }
        void SetA(Core::u8 value) { 
            registers_[AF] = (registers_[AF] & 0x00FF) | (static_cast<Core::u16>(value) << 8);
        }
        
        Core::u8 GetF() const { return static_cast<Core::u8>(registers_[AF] & 0xFF); }
        void SetF(Core::u8 value) { 
            registers_[AF] = (registers_[AF] & 0xFF00) | (value & 0xF0); // Only upper 4 bits used
        }
        
        Core::u8 GetB() const { return static_cast<Core::u8>(registers_[BC] >> 8); }
        void SetB(Core::u8 value) { 
            registers_[BC] = (registers_[BC] & 0x00FF) | (static_cast<Core::u16>(value) << 8);
        }
        
        Core::u8 GetC() const { return static_cast<Core::u8>(registers_[BC] & 0xFF); }
        void SetC(Core::u8 value) { 
            registers_[BC] = (registers_[BC] & 0xFF00) | value;
        }
        
        Core::u8 GetD() const { return static_cast<Core::u8>(registers_[DE] >> 8); }
        void SetD(Core::u8 value) { 
            registers_[DE] = (registers_[DE] & 0x00FF) | (static_cast<Core::u16>(value) << 8);
        }
        
        Core::u8 GetE() const { return static_cast<Core::u8>(registers_[DE] & 0xFF); }
        void SetE(Core::u8 value) { 
            registers_[DE] = (registers_[DE] & 0xFF00) | value;
        }
        
        Core::u8 GetH() const { return static_cast<Core::u8>(registers_[HL] >> 8); }
        void SetH(Core::u8 value) { 
            registers_[HL] = (registers_[HL] & 0x00FF) | (static_cast<Core::u16>(value) << 8);
        }
        
        Core::u8 GetL() const { return static_cast<Core::u8>(registers_[HL] & 0xFF); }
        void SetL(Core::u8 value) { 
            registers_[HL] = (registers_[HL] & 0xFF00) | value;
        }
        
        // 16-bit register access
        Core::u16 GetBC() const { return registers_[BC]; }
        void SetBC(Core::u16 value) { registers_[BC] = value; }
        
        Core::u16 GetDE() const { return registers_[DE]; }
        void SetDE(Core::u16 value) { registers_[DE] = value; }
        
        Core::u16 GetHL() const { return registers_[HL]; }
        void SetHL(Core::u16 value) { registers_[HL] = value; }
        
        Core::u16 GetAF() const { return registers_[AF]; }
        void SetAF(Core::u16 value) { registers_[AF] = value & 0xFFF0; } // Lower 4 bits always 0
        
        // Stack pointer
        Core::u16 GetSP() const { return registers_[SP]; }
        void SetSP(Core::u16 value) { registers_[SP] = value; }
        
        // Flag operations
        bool GetFlag(CPUFlags flag) const { return flags_.Test(static_cast<Core::u8>(flag)); }
        void SetFlag(CPUFlags flag, bool value) { flags_.SetCondition(static_cast<Core::u8>(flag), value); }
        
        // Game Boy specific operations
        void HALT();
        void STOP();
        bool IsHalted() const override { return halted_ || stopped_; }
        bool IsStopped() const { return stopped_; }
        void WakeFromHalt() { halted_ = false; }
        void WakeFromStop() { stopped_ = false; }
        
        // Interrupt management
        void SetIME(bool enabled) { ime_ = enabled; }
        bool GetIME() const { return ime_; }
        void SetIE(Core::u8 value) { ie_register_ = value; }
        Core::u8 GetIE() const { return ie_register_; }
        void SetIF(Core::u8 value) { if_register_ = value; }
        Core::u8 GetIF() const { return if_register_; }
        
        // Generic register interface implementation
        Core::u32 GetRegister(const std::string& name) const override;
        void SetRegister(const std::string& name, Core::u32 value) override;
        std::vector<std::string> GetRegisterNames() const override;
        
    protected:
        void HandleSpecificInterrupt(Core::InterruptType type) override;
        Core::Address GetInterruptVector(Core::InterruptType type) const override;
        void UpdateFlags(Core::u16 result) override;
        void InitializeRegisters() override;
        
    private:
        bool stopped_ = false;
        bool ime_ = false; // Interrupt Master Enable
        Core::u8 ie_register_ = 0; // Interrupt Enable
        Core::u8 if_register_ = 0; // Interrupt Flag
        
        // Interrupt vectors
        static constexpr Core::Address VBLANK_VECTOR = 0x0040;
        static constexpr Core::Address LCD_VECTOR = 0x0048;
        static constexpr Core::Address TIMER_VECTOR = 0x0050;
        static constexpr Core::Address SERIAL_VECTOR = 0x0058;
        static constexpr Core::Address JOYPAD_VECTOR = 0x0060;
    };
    
    /**
     * @brief Game Boy instruction decoder
     */
    class LR35902Decoder : public CPU::IInstructionDecoder {
    public:
        explicit LR35902Decoder(LR35902* cpu);
        
        DecodedInstruction Decode(Core::u32 opcode, Core::Address pc) override;
        bool IsValidInstruction(Core::u32 opcode) const override;
        Core::u8 GetInstructionLength(Core::u32 opcode) const override;
        
    private:
        LR35902* cpu_;
        
        struct InstructionInfo {
            std::string mnemonic;
            Core::u8 length;
            Core::u8 cycles;
            std::function<void()> handler;
        };
        
        static const std::array<InstructionInfo, 256> instruction_table_;
        static const std::array<InstructionInfo, 256> cb_instruction_table_;
        
        // Instruction implementations would go here
        // (Similar to 6502 but with Game Boy specific instructions)
    };
    
    /**
     * @brief Game Boy PPU implementation
     */
    class GameBoyPPU : public PPU::GenericPPU {
    public:
        explicit GameBoyPPU();
        
        // Game Boy LCD control registers
        enum class LCDRegister : Core::u16 {
            LCDC = 0xFF40,  // LCD Control
            STAT = 0xFF41,  // LCD Status
            SCY = 0xFF42,   // Scroll Y
            SCX = 0xFF43,   // Scroll X
            LY = 0xFF44,    // Current scanline
            LYC = 0xFF45,   // LY Compare
            DMA = 0xFF46,   // DMA Transfer
            BGP = 0xFF47,   // Background Palette
            OBP0 = 0xFF48,  // Object Palette 0
            OBP1 = 0xFF49,  // Object Palette 1
            WY = 0xFF4A,    // Window Y
            WX = 0xFF4B     // Window X
        };
        
        // LCD modes
        enum class LCDMode : Core::u8 {
            HBLANK = 0,
            VBLANK = 1,
            OAM_SEARCH = 2,
            PIXEL_TRANSFER = 3
        };
        
        // Game Boy specific methods
        void SetLCDEnabled(bool enabled);
        bool IsLCDEnabled() const;
        void SetLCDMode(LCDMode mode);
        LCDMode GetLCDMode() const;
        
        // DMG color palette
        void SetDMGPalette(Core::u8 palette_data, bool is_sprite = false, Core::u8 palette_id = 0);
        
        Core::u8 ReadRegister(Core::Address address) override;
        void WriteRegister(Core::Address address, Core::u8 value) override;
        
    protected:
        void UpdateTimings() override;
        void ProcessScanline() override;
        
    private:
        // Game Boy LCD constants
        static constexpr Core::u32 GB_SCREEN_WIDTH = 160;
        static constexpr Core::u32 GB_SCREEN_HEIGHT = 144;
        static constexpr Core::u32 GB_VRAM_SIZE = 0x2000;
        static constexpr Core::CycleCount GB_CYCLES_PER_SCANLINE = 456;
        static constexpr Core::u16 GB_SCANLINES_PER_FRAME = 154;
        
        // LCD control state
        bool lcd_enabled_ = true;
        LCDMode lcd_mode_ = LCDMode::OAM_SEARCH;
        
        // DMG palette data (2-bit to Game Boy colors)
        std::array<Core::u8, 4> dmg_bg_palette_;
        std::array<Core::u8, 4> dmg_obj_palette_0_;
        std::array<Core::u8, 4> dmg_obj_palette_1_;
        
        // Convert 2-bit Game Boy color to RGB
        PPU::Color ConvertDMGColor(Core::u8 color_id, const std::array<Core::u8, 4>& palette) const;
    };
    
    /**
     * @brief Game Boy APU implementation
     */
    class GameBoyAPU : public APU::GenericAPU {
    public:
        explicit GameBoyAPU();
        
        // Game Boy audio registers
        enum class AudioRegister : Core::u16 {
            NR10 = 0xFF10,   // Channel 1 Sweep
            NR11 = 0xFF11,   // Channel 1 Length/Wave pattern duty
            NR12 = 0xFF12,   // Channel 1 Volume envelope
            NR13 = 0xFF13,   // Channel 1 Frequency low
            NR14 = 0xFF14,   // Channel 1 Frequency high
            
            NR21 = 0xFF16,   // Channel 2 Length/Wave pattern duty
            NR22 = 0xFF17,   // Channel 2 Volume envelope
            NR23 = 0xFF18,   // Channel 2 Frequency low
            NR24 = 0xFF19,   // Channel 2 Frequency high
            
            NR30 = 0xFF1A,   // Channel 3 Sound on/off
            NR31 = 0xFF1B,   // Channel 3 Sound length
            NR32 = 0xFF1C,   // Channel 3 Select output level
            NR33 = 0xFF1D,   // Channel 3 Frequency low
            NR34 = 0xFF1E,   // Channel 3 Frequency high
            
            NR41 = 0xFF20,   // Channel 4 Sound length
            NR42 = 0xFF21,   // Channel 4 Volume envelope
            NR43 = 0xFF22,   // Channel 4 Polynomial counter
            NR44 = 0xFF23,   // Channel 4 Counter/consecutive
            
            NR50 = 0xFF24,   // Master volume
            NR51 = 0xFF25,   // Sound output terminal selection
            NR52 = 0xFF26    // Sound on/off
        };
        
        // Wave pattern RAM
        void SetWavePattern(Core::u8 index, Core::u8 data);
        Core::u8 GetWavePattern(Core::u8 index) const;
        
    private:
        // Game Boy APU constants
        static constexpr Core::f32 GB_SAMPLE_RATE = 1048576.0f / 24.0f; // ~43.7 kHz
        
        // Wave pattern RAM (32 4-bit samples)
        std::array<Core::u8, 16> wave_pattern_ram_;
    };
    
    /**
     * @brief Game Boy timer
     */
    class Timer : public Core::Component {
    public:
        explicit Timer();
        
        // Core::Component implementation
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        Core::CycleCount Step(Core::CycleCount cycles) override;
        
        bool SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        size_t GetStateSize() const override;
        
        // Timer registers
        Core::u8 ReadDIV() const { return div_register_; }
        void WriteDIV([[maybe_unused]] Core::u8 value) { div_register_ = 0; div_counter_ = 0; } // Writing resets
        
        Core::u8 ReadTIMA() const { return tima_register_; }
        void WriteTIMA(Core::u8 value) { tima_register_ = value; }
        
        Core::u8 ReadTMA() const { return tma_register_; }
        void WriteTMA(Core::u8 value) { tma_register_ = value; }
        
        Core::u8 ReadTAC() const { return tac_register_; }
        void WriteTAC(Core::u8 value);
        
        // Interrupt callback
        void SetTimerCallback(std::function<void()> callback) { timer_callback_ = callback; }
        
    private:
        Core::u8 div_register_ = 0;   // Divider register (0xFF04)
        Core::u8 tima_register_ = 0;  // Timer counter (0xFF05)
        Core::u8 tma_register_ = 0;   // Timer modulo (0xFF06)
        Core::u8 tac_register_ = 0;   // Timer control (0xFF07)
        
        Core::u16 div_counter_ = 0;
        Core::u16 timer_counter_ = 0;
        
        std::function<void()> timer_callback_;
        
        Core::u16 GetTimerFrequency() const;
        bool IsTimerEnabled() const { return (tac_register_ & 0x04) != 0; }
    };
    
    /**
     * @brief Game Boy cartridge
     */
    class GameBoyCartridge {
    public:
        struct Header {
            std::string title;
            Core::u8 cartridge_type;
            Core::u8 rom_size;
            Core::u8 ram_size;
            bool japanese;
            Core::u8 version;
            Core::u16 checksum;
            
            // Derived information
            Core::u32 rom_banks;
            Core::u32 ram_banks;
            bool has_battery;
            bool has_rtc;
            bool has_rumble;
        };
        
        GameBoyCartridge();
        ~GameBoyCartridge() = default;
        
        bool LoadFromFile(const std::string& file_path);
        bool LoadFromData(const std::vector<Core::u8>& data);
        
        Core::u8 ReadROM(Core::Address address);
        void WriteROM(Core::Address address, Core::u8 value);
        Core::u8 ReadRAM(Core::Address address);
        void WriteRAM(Core::Address address, Core::u8 value);
        
        void Reset();
        void Step(Core::CycleCount cycles);
        
        const Header& GetHeader() const { return header_; }
        bool IsLoaded() const { return !rom_data_.empty(); }
        
        bool SaveState(std::vector<Core::u8>& state) const;
        bool LoadState(const std::vector<Core::u8>& state);
        bool SaveRAM(const std::string& file_path) const;
        bool LoadRAM(const std::string& file_path);
        
    private:
        Header header_;
        std::vector<Core::u8> rom_data_;
        std::vector<Core::u8> ram_data_;
        
        // MBC state
        Core::u8 current_rom_bank_ = 1;
        Core::u8 current_ram_bank_ = 0;
        bool ram_enabled_ = false;
        bool banking_mode_ = false; // false = ROM, true = RAM
        
        bool ParseHeader(const std::vector<Core::u8>& data);
        void SetupBanking();
        
        // MBC implementations
        void WriteMBC1(Core::Address address, Core::u8 value);
        void WriteMBC3(Core::Address address, Core::u8 value);
        void WriteMBC5(Core::Address address, Core::u8 value);
    };
    
    /**
     * @brief Game Boy joypad
     */
    class Joypad : public Core::Component {
    public:
        enum class Button : Core::u8 {
            RIGHT = 0,
            LEFT = 1,
            UP = 2,
            DOWN = 3,
            A = 4,
            B = 5,
            SELECT = 6,
            START = 7
        };
        
        explicit Joypad();
        
        // Core::Component implementation
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        Core::CycleCount Step(Core::CycleCount cycles) override;
        
        bool SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        size_t GetStateSize() const override;
        
        // Button input
        void SetButton(Button button, bool pressed);
        bool GetButton(Button button) const;
        
        // Register access
        Core::u8 ReadJOYP() const;
        void WriteJOYP(Core::u8 value);
        
        // Interrupt callback
        void SetJoypadCallback(std::function<void()> callback) { joypad_callback_ = callback; }
        
    private:
        std::array<bool, 8> buttons_;
        Core::u8 joyp_register_ = 0xFF;
        std::function<void()> joypad_callback_;
    };
    
    /**
     * @brief Main Game Boy system implementation
     */
    class GameBoySystem : public Core::EmulatorSystem {
    public:
        explicit GameBoySystem();
        ~GameBoySystem() override = default;
        
        // Core::EmulatorSystem implementation
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        
        void Run() override;
        void Pause() override;
        void Resume();
        void Step() override;
        void Stop() override;
        
        bool LoadROM(const std::string& rom_path) override;
        void UnloadROM() override;
        
        bool SaveState(const std::string& file_path) const override;
        bool LoadState(const std::string& file_path) override;
        
        // Game Boy specific methods
        void SetJoypadInput(Joypad::Button button, bool pressed);
        void SaveBattery(const std::string& save_path) const;
        void LoadBattery(const std::string& save_path);
        
        // Component access
        std::shared_ptr<LR35902> GetCPU() const { return cpu_; }
        std::shared_ptr<GameBoyPPU> GetPPU() const { return ppu_; }
        std::shared_ptr<GameBoyAPU> GetAPU() const { return apu_; }
        std::shared_ptr<Memory::MMU> GetMemory() const { return memory_; }
        std::shared_ptr<GameBoyCartridge> GetCartridge() const { return cartridge_; }
        std::shared_ptr<Timer> GetTimer() const { return timer_; }
        std::shared_ptr<Joypad> GetJoypad() const { return joypad_; }
        
        // Memory mapping
        Core::u8 ReadMemory(Core::Address address);
        void WriteMemory(Core::Address address, Core::u8 value);
        
    private:
        // Core components
        std::shared_ptr<LR35902> cpu_;
        std::shared_ptr<GameBoyPPU> ppu_;
        std::shared_ptr<GameBoyAPU> apu_;
        std::shared_ptr<Memory::MMU> memory_;
        std::shared_ptr<GameBoyCartridge> cartridge_;
        std::shared_ptr<Timer> timer_;
        std::shared_ptr<Joypad> joypad_;
        
        // State
        bool initialized_ = false;
        bool rom_loaded_ = false;
        bool running_ = false;
        bool paused_ = false;
        Core::u64 frame_count_ = 0;
        std::vector<Core::u8> rom_data_;
        std::string rom_path;
        
        // Timing
        Core::CycleCount master_clock_ = 0;
        static constexpr Core::CycleCount MASTER_CLOCK_RATE = 4194304; // 4.194304 MHz
        
        // Memory map setup
        void SetupMemoryMap();
        void MapCartridge();
        
        // I/O handlers
        Core::u8 ReadIO(Core::Address address);
        void WriteIO(Core::Address address, Core::u8 value);
        
        // Interrupt handling
        void CheckInterrupts();
        void TriggerInterrupt(Core::InterruptType type);
        
        // Callbacks
        void OnVBlank();
        void OnTimerOverflow();
        void OnJoypadPress();
        
        // Synchronization
        void RunFrame();
        void StepComponents();
    };
}
