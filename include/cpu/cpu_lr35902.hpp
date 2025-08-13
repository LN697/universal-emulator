#pragma once

#include "cpu/advanced_cpu.hpp"
#include "core/types.hpp"
#include <memory>
#include <vector>
#include <functional>
#include <cstring> // for memset

namespace Emulator::CPU {

    // Sharp LR35902 CPU for Game Boy
    // This CPU is based on the Intel 8080 and Zilog Z80 with custom modifications
    class CPULR35902 : public AdvancedCPU<u16, 6, u8> {
    public:
        using Address = Core::Address;
        using u8 = Core::u8;
        using u16 = Core::u16;
        using s8 = Core::s8;

        // Constructor
        explicit CPULR35902(Memory::IMemory* memory);
        
        // Core CPU interface
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        void HandleInterrupt(Core::InterruptType type) override;
        
        // Register access
        Core::u32 GetRegister(const std::string& name) const override;
        void SetRegister(const std::string& name, Core::u32 value) override;
        std::vector<std::string> GetRegisterNames() const override;
        
        // Game Boy specific interrupt handling
        void SetInterruptEnable(u8 value) { interrupt_enable_ = value; }
        void SetInterruptFlag(u8 value) { interrupt_flag_ = value; }
        u8 GetInterruptEnable() const { return interrupt_enable_; }
        u8 GetInterruptFlag() const { return interrupt_flag_; }
        
        // Game Boy specific features
        void SetHalted(bool halted) { halted_ = halted; }
        bool IsHalted() const { return halted_; }
        void SetStopped(bool stopped) { stopped_ = stopped; }
        bool IsStopped() const { return stopped_; }
        
        // CPU state for debugging
        std::string GetStateString() const;

    protected:
        void HandleSpecificInterrupt(Core::InterruptType type) override;
        Core::Address GetInterruptVector(Core::InterruptType type) const override;

    private:
        // Game Boy specific registers (8-bit view)
        enum RegisterIndex8 {
            B = 0, C = 1, D = 2, E = 3, H = 4, L = 5, F = 6, A = 7
        };
        
        // Game Boy specific registers (16-bit view)
        enum RegisterIndex16 {
            BC = 0, DE = 1, HL = 2, AF = 3
        };
        
        // Flag register bits
        enum Flags {
            ZERO = 0x80,        // Z flag - Zero
            SUBTRACT = 0x40,    // N flag - Subtract (for BCD)
            HALF_CARRY = 0x20,  // H flag - Half Carry
            CARRY = 0x10        // C flag - Carry
        };
        
        // Game Boy interrupt vectors
        static constexpr Address VBLANK_VECTOR = 0x0040;
        static constexpr Address LCD_VECTOR = 0x0048;
        static constexpr Address TIMER_VECTOR = 0x0050;
        static constexpr Address SERIAL_VECTOR = 0x0058;
        static constexpr Address JOYPAD_VECTOR = 0x0060;
        
        // Game Boy interrupt types
        static constexpr u8 INT_VBLANK = 0x01;
        static constexpr u8 INT_LCD = 0x02;
        static constexpr u8 INT_TIMER = 0x04;
        static constexpr u8 INT_SERIAL = 0x08;
        static constexpr u8 INT_JOYPAD = 0x10;
        
        // Register storage (stored as pairs for 16-bit access)
        union {
            struct {
                u8 low, high;
            } byte_regs[4];
            u16 word_regs[4];
        } registers_;
        
        // Game Boy specific state
        u8 interrupt_enable_;   // IE register
        u8 interrupt_flag_;     // IF register
        bool halted_;           // CPU halted state
        bool stopped_;          // CPU stopped state (STOP instruction)
        bool ime_;              // Interrupt Master Enable
        bool ime_delay_;        // IME delayed enable (after EI)
        
        // Private helper functions
        void InitializeRegisters();
        void CheckInterrupts();
        void ServiceInterrupt(u8 interrupt_bit, Address vector);
        
        // Register accessors (8-bit)
        u8 GetRegister8(RegisterIndex8 reg) const;
        void SetRegister8(RegisterIndex8 reg, u8 value);
        
        // Register accessors (16-bit)
        u16 GetRegister16(RegisterIndex16 reg) const;
        void SetRegister16(RegisterIndex16 reg, u16 value);
        
        // Convenience accessors
        u8 GetA() const { return GetRegister8(A); }
        void SetA(u8 value) { SetRegister8(A, value); }
        u8 GetF() const { return GetRegister8(F); }
        void SetF(u8 value) { SetRegister8(F, value & 0xF0); } // Lower 4 bits always 0
        
        u8 GetB() const { return GetRegister8(B); }
        void SetB(u8 value) { SetRegister8(B, value); }
        u8 GetC() const { return GetRegister8(C); }
        void SetC(u8 value) { SetRegister8(C, value); }
        
        u8 GetD() const { return GetRegister8(D); }
        void SetD(u8 value) { SetRegister8(D, value); }
        u8 GetE() const { return GetRegister8(E); }
        void SetE(u8 value) { SetRegister8(E, value); }
        
        u8 GetH() const { return GetRegister8(H); }
        void SetH(u8 value) { SetRegister8(H, value); }
        u8 GetL() const { return GetRegister8(L); }
        void SetL(u8 value) { SetRegister8(L, value); }
        
        u16 GetBC() const { return GetRegister16(BC); }
        void SetBC(u16 value) { SetRegister16(BC, value); }
        u16 GetDE() const { return GetRegister16(DE); }
        void SetDE(u16 value) { SetRegister16(DE, value); }
        u16 GetHL() const { return GetRegister16(HL); }
        void SetHL(u16 value) { SetRegister16(HL, value); }
        u16 GetAF() const { return GetRegister16(AF); }
        void SetAF(u16 value) { SetRegister16(AF, value & 0xFFF0); } // Lower 4 bits of F always 0
        
        // Flag operations
        bool GetFlag(Flags flag) const { return (GetF() & flag) != 0; }
        void SetFlag(Flags flag, bool value);
        void UpdateFlags(u16 result);
        void UpdateFlagsZN(u8 result);
        
        // Memory operations with timing
        u8 ReadByte(Address addr);
        void WriteByte(Address addr, u8 value);
        u16 ReadWord(Address addr);
        void WriteWord(Address addr, u16 value);
        
        // Stack operations
        void Push8(u8 value);
        u8 Pop8();
        void Push16(u16 value);
        u16 Pop16();
        
        // Instruction implementations
        
        // 8-bit load instructions
        void Execute_LD_r8_r8(u8 dst_reg, u8 src_reg);
        void Execute_LD_r8_n8(u8 reg);
        void Execute_LD_r8_HL(u8 reg);
        void Execute_LD_HL_r8(u8 reg);
        void Execute_LD_HL_n8();
        void Execute_LD_A_BC();
        void Execute_LD_A_DE();
        void Execute_LD_A_HLI();
        void Execute_LD_A_HLD();
        void Execute_LD_BC_A();
        void Execute_LD_DE_A();
        void Execute_LD_HLI_A();
        void Execute_LD_HLD_A();
        void Execute_LD_A_n16();
        void Execute_LD_n16_A();
        void Execute_LDH_A_n8();
        void Execute_LDH_n8_A();
        void Execute_LDH_A_C();
        void Execute_LDH_C_A();
        
        // 16-bit load instructions
        void Execute_LD_r16_n16(RegisterIndex16 reg);
        void Execute_LD_n16_SP();
        void Execute_LD_SP_HL();
        void Execute_PUSH_r16(RegisterIndex16 reg);
        void Execute_POP_r16(RegisterIndex16 reg);
        
        // 8-bit arithmetic
        void Execute_ADD_A_r8(u8 value);
        void Execute_ADD_A_HL();
        void Execute_ADD_A_n8();
        void Execute_ADC_A_r8(u8 value);
        void Execute_ADC_A_HL();
        void Execute_ADC_A_n8();
        void Execute_SUB_A_r8(u8 value);
        void Execute_SUB_A_HL();
        void Execute_SUB_A_n8();
        void Execute_SBC_A_r8(u8 value);
        void Execute_SBC_A_HL();
        void Execute_SBC_A_n8();
        void Execute_AND_A_r8(u8 value);
        void Execute_AND_A_HL();
        void Execute_AND_A_n8();
        void Execute_XOR_A_r8(u8 value);
        void Execute_XOR_A_HL();
        void Execute_XOR_A_n8();
        void Execute_OR_A_r8(u8 value);
        void Execute_OR_A_HL();
        void Execute_OR_A_n8();
        void Execute_CP_A_r8(u8 value);
        void Execute_CP_A_HL();
        void Execute_CP_A_n8();
        void Execute_INC_r8(RegisterIndex8 reg);
        void Execute_INC_HL();
        void Execute_DEC_r8(RegisterIndex8 reg);
        void Execute_DEC_HL();
        
        // 16-bit arithmetic
        void Execute_ADD_HL_r16(RegisterIndex16 reg);
        void Execute_ADD_HL_SP();
        void Execute_ADD_SP_s8();
        void Execute_INC_r16(RegisterIndex16 reg);
        void Execute_INC_SP();
        void Execute_DEC_r16(RegisterIndex16 reg);
        void Execute_DEC_SP();
        
        // Bit operations
        void Execute_RLCA();
        void Execute_RLA();
        void Execute_RRCA();
        void Execute_RRA();
        void Execute_RLC_r8(RegisterIndex8 reg);
        void Execute_RLC_HL();
        void Execute_RL_r8(RegisterIndex8 reg);
        void Execute_RL_HL();
        void Execute_RRC_r8(RegisterIndex8 reg);
        void Execute_RRC_HL();
        void Execute_RR_r8(RegisterIndex8 reg);
        void Execute_RR_HL();
        void Execute_SLA_r8(RegisterIndex8 reg);
        void Execute_SLA_HL();
        void Execute_SRA_r8(RegisterIndex8 reg);
        void Execute_SRA_HL();
        void Execute_SRL_r8(RegisterIndex8 reg);
        void Execute_SRL_HL();
        void Execute_SWAP_r8(RegisterIndex8 reg);
        void Execute_SWAP_HL();
        void Execute_BIT_n_r8(u8 bit, RegisterIndex8 reg);
        void Execute_BIT_n_HL(u8 bit);
        void Execute_SET_n_r8(u8 bit, RegisterIndex8 reg);
        void Execute_SET_n_HL(u8 bit);
        void Execute_RES_n_r8(u8 bit, RegisterIndex8 reg);
        void Execute_RES_n_HL(u8 bit);
        
        // Jump/call instructions
        void Execute_JP_n16();
        void Execute_JP_HL();
        void Execute_JP_cc_n16(bool condition);
        void Execute_JR_s8();
        void Execute_JR_cc_s8(bool condition);
        void Execute_CALL_n16();
        void Execute_CALL_cc_n16(bool condition);
        void Execute_RET();
        void Execute_RET_cc(bool condition);
        void Execute_RETI();
        void Execute_RST_n(u8 vector);
        
        // Miscellaneous
        void Execute_DAA();
        void Execute_CPL();
        void Execute_CCF();
        void Execute_SCF();
        void Execute_NOP();
        void Execute_HALT();
        void Execute_STOP();
        void Execute_DI();
        void Execute_EI();
        
        // Helper functions
        void AddCycles(u8 cycles);
        bool CheckCondition(u8 condition) const;
        u8 RotateLeft(u8 value, bool through_carry = false);
        u8 RotateRight(u8 value, bool through_carry = false);
        u8 ShiftLeft(u8 value);
        u8 ShiftRightArithmetic(u8 value);
        u8 ShiftRightLogical(u8 value);
        u8 SwapNibbles(u8 value);
        
        // Decoder for LR35902 instruction set
        class LR35902Decoder : public IInstructionDecoder {
        public:
            explicit LR35902Decoder(CPULR35902* cpu) : cpu_(cpu) {
                InitializeInstructionTable();
            }
            
            DecodedInstruction Decode(Core::u32 opcode, Core::Address pc) override;
            bool IsValidInstruction(Core::u32 opcode) const override;
            Core::u8 GetInstructionLength(Core::u32 opcode) const override;
            
        private:
            CPULR35902* cpu_;
            
            // Addressing modes for Game Boy
            enum AddressingMode {
                IMPLIED,
                IMMEDIATE_8,
                IMMEDIATE_16,
                REGISTER_8,
                REGISTER_16,
                MEMORY_HL,
                MEMORY_BC,
                MEMORY_DE,
                MEMORY_IMMEDIATE_16,
                MEMORY_OFFSET_8,
                RELATIVE_8,
                BIT_OPERATION,
                CB_PREFIX
            };
            
            struct InstructionInfo {
                std::string mnemonic;
                AddressingMode mode;
                u8 bytes;
                u8 cycles;
                u8 cycles_branch; // For conditional instructions
                std::function<void()> handler;
            };
            
            std::vector<InstructionInfo> instruction_table_;
            std::vector<InstructionInfo> cb_instruction_table_;
            
            void InitializeInstructionTable();
            void InitializeCBInstructionTable();
        };
        
        std::unique_ptr<LR35902Decoder> decoder_lr35902_;
    };

} // namespace Emulator::CPU
