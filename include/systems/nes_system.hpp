#pragma once

#include "core/component.hpp"
#include "cpu/cpu_core.hpp"
#include "memory/memory.hpp"
#include "ppu/ppu.hpp"
#include "apu/apu.hpp"
#include "jit/jit_compiler.hpp"

namespace Emulator::Systems::NES {
    /**
     * @brief NES-specific CPU flags
     */
    enum class CPUFlags : Core::u8 {
        CARRY = 0x01,
        ZERO = 0x02,
        INTERRUPT_DISABLE = 0x04,
        DECIMAL = 0x08,
        BREAK = 0x10,
        UNUSED = 0x20,
        OVERFLOW = 0x40,
        NEGATIVE = 0x80
    };
    
    /**
     * @brief 6502 CPU implementation for NES
     */
    class CPU6502 : public CPU::GenericCPU<Core::u16, 3, Core::u8> {
    public:
        explicit CPU6502(Memory::IMemory* memory);
        virtual ~CPU6502() = default;
        
        // Register indices
        enum Registers : size_t {
            A = 0,      // Accumulator
            X = 1,      // X index register
            Y = 2       // Y index register
        };
        
        // 6502-specific methods
        Core::u8 GetAccumulator() const { return static_cast<Core::u8>(registers_[A]); }
        void SetAccumulator(Core::u8 value) { registers_[A] = value; }
        
        Core::u8 GetX() const { return static_cast<Core::u8>(registers_[X]); }
        void SetX(Core::u8 value) { registers_[X] = value; }
        
        Core::u8 GetY() const { return static_cast<Core::u8>(registers_[Y]); }
        void SetY(Core::u8 value) { registers_[Y] = value; }
        
        // Status register access
        bool GetFlag(CPUFlags flag) const { return flags_.Test(static_cast<Core::u8>(flag)); }
        void SetFlag(CPUFlags flag, bool value) { flags_.SetCondition(static_cast<Core::u8>(flag), value); }
        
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
        // Interrupt vectors
        static constexpr Core::Address NMI_VECTOR = 0xFFFA;
        static constexpr Core::Address RESET_VECTOR = 0xFFFC;
        static constexpr Core::Address IRQ_VECTOR = 0xFFFE;
        
        // Stack base address
        static constexpr Core::Address STACK_BASE = 0x0100;
    };
    
    /**
     * @brief 6502 instruction decoder
     */
    class CPU6502Decoder : public CPU::IInstructionDecoder {
    public:
        explicit CPU6502Decoder(CPU6502* cpu);
        
        DecodedInstruction Decode(Core::u32 opcode, Core::Address pc) override;
        bool IsValidInstruction(Core::u32 opcode) const override;
        Core::u8 GetInstructionLength(Core::u32 opcode) const override;
        
    private:
        CPU6502* cpu_;
        
        // Addressing modes
        enum class AddressingMode : Core::u8 {
            IMPLIED,
            ACCUMULATOR,
            IMMEDIATE,
            ZERO_PAGE,
            ZERO_PAGE_X,
            ZERO_PAGE_Y,
            RELATIVE,
            ABSOLUTE,
            ABSOLUTE_X,
            ABSOLUTE_Y,
            INDIRECT,
            INDEXED_INDIRECT,
            INDIRECT_INDEXED
        };
        
        struct InstructionInfo {
            std::string mnemonic;
            AddressingMode addressing_mode;
            Core::u8 cycles;
            bool page_cross_penalty;
            std::function<void()> handler;
        };
        
        static const std::array<InstructionInfo, 256> instruction_table_;
        
        // Helper methods
        Core::Address GetOperandAddress(AddressingMode mode, Core::Address pc);
        Core::u8 GetInstructionSize(AddressingMode mode) const;
        
        // Instruction implementations
        void ADC(Core::u8 value);  // Add with carry
        void AND(Core::u8 value);  // Logical AND
        void ASL(Core::Address addr = 0, bool accumulator = false);  // Arithmetic shift left
        void BCC(Core::s8 offset); // Branch if carry clear
        void BCS(Core::s8 offset); // Branch if carry set
        void BEQ(Core::s8 offset); // Branch if equal
        void BIT(Core::u8 value);  // Bit test
        void BMI(Core::s8 offset); // Branch if minus
        void BNE(Core::s8 offset); // Branch if not equal
        void BPL(Core::s8 offset); // Branch if plus
        void BRK();                // Force interrupt
        void BVC(Core::s8 offset); // Branch if overflow clear
        void BVS(Core::s8 offset); // Branch if overflow set
        void CLC();                // Clear carry
        void CLD();                // Clear decimal
        void CLI();                // Clear interrupt disable
        void CLV();                // Clear overflow
        void CMP(Core::u8 value);  // Compare accumulator
        void CPX(Core::u8 value);  // Compare X register
        void CPY(Core::u8 value);  // Compare Y register
        void DEC(Core::Address addr); // Decrement memory
        void DEX();                // Decrement X
        void DEY();                // Decrement Y
        void EOR(Core::u8 value);  // Exclusive OR
        void INC(Core::Address addr); // Increment memory
        void INX();                // Increment X
        void INY();                // Increment Y
        void JMP(Core::Address addr); // Jump
        void JSR(Core::Address addr); // Jump to subroutine
        void LDA(Core::u8 value);  // Load accumulator
        void LDX(Core::u8 value);  // Load X register
        void LDY(Core::u8 value);  // Load Y register
        void LSR(Core::Address addr = 0, bool accumulator = false); // Logical shift right
        void NOP();                // No operation
        void ORA(Core::u8 value);  // Logical OR
        void PHA();                // Push accumulator
        void PHP();                // Push processor status
        void PLA();                // Pull accumulator
        void PLP();                // Pull processor status
        void ROL(Core::Address addr = 0, bool accumulator = false); // Rotate left
        void ROR(Core::Address addr = 0, bool accumulator = false); // Rotate right
        void RTI();                // Return from interrupt
        void RTS();                // Return from subroutine
        void SBC(Core::u8 value);  // Subtract with carry
        void SEC();                // Set carry
        void SED();                // Set decimal
        void SEI();                // Set interrupt disable
        void STA(Core::Address addr); // Store accumulator
        void STX(Core::Address addr); // Store X register
        void STY(Core::Address addr); // Store Y register
        void TAX();                // Transfer A to X
        void TAY();                // Transfer A to Y
        void TSX();                // Transfer SP to X
        void TXA();                // Transfer X to A
        void TXS();                // Transfer X to SP
        void TYA();                // Transfer Y to A
    };
    
    /**
     * @brief NES PPU implementation
     */
    class NesPPU : public PPU::GenericPPU {
    public:
        explicit NesPPU();
        
        // NES-specific PPU registers
        enum class PPURegister : Core::u16 {
            PPUCTRL = 0x2000,
            PPUMASK = 0x2001,
            PPUSTATUS = 0x2002,
            OAMADDR = 0x2003,
            OAMDATA = 0x2004,
            PPUSCROLL = 0x2005,
            PPUADDR = 0x2006,
            PPUDATA = 0x2007
        };
        
        // NES-specific methods
        void SetMirroring(bool vertical);
        void SetChrROM(const std::vector<Core::u8>& chr_data);
        
        // PPU register implementation
        Core::u8 ReadRegister(Core::Address address) override;
        void WriteRegister(Core::Address address, Core::u8 value) override;
        
    protected:
        void UpdateTimings() override;
        
    private:
        // NES PPU constants
        static constexpr Core::u32 NES_SCREEN_WIDTH = 256;
        static constexpr Core::u32 NES_SCREEN_HEIGHT = 240;
        static constexpr Core::u32 NES_VRAM_SIZE = 0x4000;
        static constexpr Core::CycleCount NES_CYCLES_PER_SCANLINE = 341;
        static constexpr Core::u16 NES_SCANLINES_PER_FRAME = 262;
        
        // Mirroring mode
        bool vertical_mirroring_ = true;
        
        // CHR-ROM data
        std::vector<Core::u8> chr_rom_;
        
        // Helper methods
        Core::Address MapVRAMAddress(Core::Address address) const;
        void IncrementVRAMAddress();
    };
    
    /**
     * @brief NES APU implementation
     */
    class NesAPU : public APU::GenericAPU {
    public:
        explicit NesAPU();
        
        // NES-specific APU registers
        enum class APURegister : Core::u16 {
            SQ1_VOL = 0x4000,    // Square 1 volume/duty
            SQ1_SWEEP = 0x4001,  // Square 1 sweep
            SQ1_LO = 0x4002,     // Square 1 frequency low
            SQ1_HI = 0x4003,     // Square 1 frequency high
            
            SQ2_VOL = 0x4004,    // Square 2 volume/duty
            SQ2_SWEEP = 0x4005,  // Square 2 sweep
            SQ2_LO = 0x4006,     // Square 2 frequency low
            SQ2_HI = 0x4007,     // Square 2 frequency high
            
            TRI_LINEAR = 0x4008, // Triangle linear counter
            TRI_LO = 0x400A,     // Triangle frequency low
            TRI_HI = 0x400B,     // Triangle frequency high
            
            NOISE_VOL = 0x400C,  // Noise volume
            NOISE_LO = 0x400E,   // Noise frequency low
            NOISE_HI = 0x400F,   // Noise frequency high
            
            DMC_FREQ = 0x4010,   // DMC frequency
            DMC_RAW = 0x4011,    // DMC raw
            DMC_START = 0x4012,  // DMC start
            DMC_LEN = 0x4013,    // DMC length
            
            SND_CHN = 0x4015,    // Sound channels enable
            JOY1 = 0x4016,       // Joypad 1 (also frame counter)
            JOY2 = 0x4017        // Joypad 2 (also frame counter control)
        };
        
        // NES-specific methods
        void SetFrameCounterMode(bool five_step_mode);
        
    protected:
        void StepFrameCounter() override;
        
    private:
        // NES APU constants
        static constexpr Core::f32 NES_SAMPLE_RATE = 1789773.0f / 40.0f; // ~44.7 kHz
    };
    
    /**
     * @brief NES cartridge/mapper interface
     */
    class IMapper {
    public:
        virtual ~IMapper() = default;
        
        virtual Core::u8 ReadPRG(Core::Address address) = 0;
        virtual void WritePRG(Core::Address address, Core::u8 value) = 0;
        virtual Core::u8 ReadCHR(Core::Address address) = 0;
        virtual void WriteCHR(Core::Address address, Core::u8 value) = 0;
        
        virtual bool GetMirroring() const = 0; // false = horizontal, true = vertical
        virtual bool HasIRQ() const { return false; }
        virtual void ClearIRQ() {}
        
        virtual void Reset() = 0;
        virtual void Step([[maybe_unused]] Core::CycleCount cycles) {}
        
        virtual bool SaveState(std::vector<Core::u8>& state) const = 0;
        virtual bool LoadState(const std::vector<Core::u8>& state) = 0;
    };
    
    /**
     * @brief NROM mapper (Mapper 0)
     */
    class MapperNROM : public IMapper {
    public:
        explicit MapperNROM(const std::vector<Core::u8>& prg_rom, 
                           const std::vector<Core::u8>& chr_rom,
                           bool vertical_mirroring);
        
        Core::u8 ReadPRG(Core::Address address) override;
        void WritePRG(Core::Address address, Core::u8 value) override;
        Core::u8 ReadCHR(Core::Address address) override;
        void WriteCHR(Core::Address address, Core::u8 value) override;
        
        bool GetMirroring() const override { return vertical_mirroring_; }
        void Reset() override {}
        
        bool SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        
    private:
        std::vector<Core::u8> prg_rom_;
        std::vector<Core::u8> chr_rom_;
        std::vector<Core::u8> chr_ram_; // For games without CHR-ROM
        bool vertical_mirroring_;
    };
    
    /**
     * @brief NES cartridge
     */
    class Cartridge {
    public:
        struct Header {
            Core::u8 prg_rom_size;      // Size in 16KB units
            Core::u8 chr_rom_size;      // Size in 8KB units
            Core::u8 mapper_number;
            bool vertical_mirroring;
            bool battery_backed_ram;
            bool trainer_present;
            bool four_screen_vram;
        };
        
        Cartridge();
        ~Cartridge() = default;
        
        bool LoadFromFile(const std::string& file_path);
        bool LoadFromData(const std::vector<Core::u8>& data);
        
        Core::u8 ReadPRG(Core::Address address);
        void WritePRG(Core::Address address, Core::u8 value);
        Core::u8 ReadCHR(Core::Address address);
        void WriteCHR(Core::Address address, Core::u8 value);
        
        bool GetMirroring() const;
        bool HasIRQ() const;
        void ClearIRQ();
        
        void Reset();
        void Step(Core::CycleCount cycles);
        
        const Header& GetHeader() const { return header_; }
        bool IsLoaded() const { return mapper_ != nullptr; }
        
        bool SaveState(std::vector<Core::u8>& state) const;
        bool LoadState(const std::vector<Core::u8>& state);
        
    private:
        Header header_;
        std::unique_ptr<IMapper> mapper_;
        
        bool ParseHeader(const std::vector<Core::u8>& data);
        std::unique_ptr<IMapper> CreateMapper(Core::u8 mapper_number,
                                            const std::vector<Core::u8>& prg_rom,
                                            const std::vector<Core::u8>& chr_rom,
                                            bool vertical_mirroring);
    };
    
    /**
     * @brief NES input controller
     */
    class Controller {
    public:
        enum class Button : Core::u8 {
            A = 0,
            B = 1,
            SELECT = 2,
            START = 3,
            UP = 4,
            DOWN = 5,
            LEFT = 6,
            RIGHT = 7
        };
        
        Controller();
        
        void SetButton(Button button, bool pressed);
        bool GetButton(Button button) const;
        
        void Strobe();
        Core::u8 Read();
        
        void Reset();
        
    private:
        std::array<bool, 8> buttons_;
        Core::u8 shift_register_;
        bool strobe_state_;
    };
    
    /**
     * @brief Main NES system implementation
     */
    class NESSystem : public Core::EmulatorSystem {
    public:
        explicit NESSystem();
        ~NESSystem() override = default;
        
        // Core::EmulatorSystem implementation
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        
        void Run() override;
        void Pause() override;
        void Step() override;
        void Stop() override;
        
        bool LoadROM(const std::string& rom_path) override;
        void UnloadROM() override;
        
        bool SaveState(const std::string& file_path) const override;
        bool LoadState(const std::string& file_path) override;
        
        // NES-specific methods
        void SetController(Core::u8 port, std::shared_ptr<Controller> controller);
        std::shared_ptr<Controller> GetController(Core::u8 port) const;
        
        void EnableJIT(bool enable);
        bool IsJITEnabled() const { return jit_enabled_; }
        
        // Component access
        std::shared_ptr<CPU6502> GetCPU() const { return cpu_; }
        std::shared_ptr<NesPPU> GetPPU() const { return ppu_; }
        std::shared_ptr<NesAPU> GetAPU() const { return apu_; }
        std::shared_ptr<Memory::MMU> GetMemory() const { return memory_; }
        std::shared_ptr<Cartridge> GetCartridge() const { return cartridge_; }
        
        // Memory mapping
        Core::u8 ReadMemory(Core::Address address);
        void WriteMemory(Core::Address address, Core::u8 value);
        
    private:
        // Core components
        std::shared_ptr<CPU6502> cpu_;
        std::shared_ptr<NesPPU> ppu_;
        std::shared_ptr<NesAPU> apu_;
        std::shared_ptr<Memory::MMU> memory_;
        std::shared_ptr<Cartridge> cartridge_;
        
        // State
        bool is_initialized_ = false;
        
        // Controllers
        std::array<std::shared_ptr<Controller>, 2> controllers_;
        
        // JIT compiler
        std::unique_ptr<JIT::GenericDynamicRecompiler> jit_compiler_;
        bool jit_enabled_ = false;
        
        // Timing
        Core::CycleCount master_clock_ = 0;
        static constexpr Core::CycleCount MASTER_CLOCK_RATE = 21477272; // NTSC
        static constexpr Core::CycleCount CPU_DIVIDER = 12;
        static constexpr Core::CycleCount PPU_DIVIDER = 4;
        
        // Memory map setup
        void SetupMemoryMap();
        void MapCartridge();
        
        // I/O handlers
        Core::u8 ReadController(Core::Address address);
        void WriteController(Core::Address address, Core::u8 value);
        
        // Synchronization
        void SyncComponents();
        void RunFrame();
        void StepComponents();
        
        // Callbacks
        void OnVBlank();
        void OnAPUIRQ();
        void OnMapperIRQ();
    };
}
