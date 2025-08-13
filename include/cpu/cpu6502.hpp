#pragma once

#include "cpu/advanced_cpu.hpp"
#include "memory/memory.hpp"
#include <array>
#include <unordered_map>

namespace Emulator::CPU {

    /**
     * @brief Comprehensive MOS 6502 CPU implementation for NES
     */
    class CPU6502 : public AdvancedCPU<u8, 3, u8> {
    public:
        // 6502 Registers
        enum Register : u8 {
            A = 0,  // Accumulator
            X = 1,  // Index Register X
            Y = 2   // Index Register Y
        };
        
        // 6502 Processor Status Flags
        enum StatusFlag : u8 {
            CARRY = 0x01,        // C - Carry Flag
            ZERO = 0x02,         // Z - Zero Flag
            INTERRUPT = 0x04,    // I - Interrupt Disable
            DECIMAL = 0x08,      // D - Decimal Mode (unused in NES)
            BREAK = 0x10,        // B - Break Command
            UNUSED = 0x20,       // Unused (always 1)
            OVERFLOW = 0x40,     // V - Overflow Flag
            NEGATIVE = 0x80      // N - Negative Flag
        };
        
        // NES-specific interrupt vectors
        static constexpr Address NMI_VECTOR = 0xFFFA;
        static constexpr Address RESET_VECTOR = 0xFFFC;
        static constexpr Address IRQ_VECTOR = 0xFFFE;
        
        explicit CPU6502(Memory::IMemory* memory);
        
        // ICPUCore implementation
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        
        void HandleInterrupt(Core::InterruptType type) override;
        
        // Register access
        Core::u32 GetRegister(const std::string& name) const override;
        void SetRegister(const std::string& name, Core::u32 value) override;
        std::vector<std::string> GetRegisterNames() const override;
        
        // 6502-specific accessors
        u8 GetAccumulator() const { return registers_[A]; }
        void SetAccumulator(u8 value) { registers_[A] = value; }
        
        u8 GetX() const { return registers_[X]; }
        void SetX(u8 value) { registers_[X] = value; }
        
        u8 GetY() const { return registers_[Y]; }
        void SetY(u8 value) { registers_[Y] = value; }
        
        // Flag operations
        bool GetFlag(StatusFlag flag) const { return flags_.Test(flag); }
        void SetFlag(StatusFlag flag, bool value) { 
            if (value) flags_.Set(flag); 
            else flags_.Clear(flag); 
        }
        
        // NES-specific features
        void SetNMILine(bool state);
        void SetIRQLine(bool state);
        bool IsNMIPending() const { return nmi_pending_; }
        bool IsIRQPending() const { return irq_pending_; }
        
        // Addressing mode support
        enum AddressingMode {
            IMPLICIT,       // No operand (e.g., NOP, CLC)
            ACCUMULATOR,    // Operates on accumulator (e.g., ASL A)
            IMMEDIATE,      // 8-bit immediate value (e.g., LDA #$10)
            ZERO_PAGE,      // Zero page address (e.g., LDA $10)
            ZERO_PAGE_X,    // Zero page + X (e.g., LDA $10,X)
            ZERO_PAGE_Y,    // Zero page + Y (e.g., LDX $10,Y)
            ABSOLUTE,       // 16-bit absolute address (e.g., JMP $1234)
            ABSOLUTE_X,     // Absolute + X (e.g., LDA $1234,X)
            ABSOLUTE_Y,     // Absolute + Y (e.g., LDA $1234,Y)
            INDIRECT,       // Indirect (e.g., JMP ($1234))
            INDEXED_INDIRECT,  // (Zero page + X) (e.g., LDA ($10,X))
            INDIRECT_INDEXED,  // (Zero page) + Y (e.g., LDA ($10),Y)
            RELATIVE        // Relative branch (e.g., BNE $10)
        };
        
    protected:
        void HandleSpecificInterrupt(Core::InterruptType type) override;
        Core::Address GetInterruptVector(Core::InterruptType type) const override;
        void UpdateFlags(u8 result) override;
        void InitializeRegisters() override;
        
    private:
        // NES interrupt state
        bool nmi_pending_ = false;
        bool irq_pending_ = false;
        bool nmi_edge_ = false;
        
        // Instruction decoder
        class CPU6502Decoder : public IInstructionDecoder {
        public:
            explicit CPU6502Decoder(CPU6502* cpu) : cpu_(cpu) {
                InitializeInstructionTable();
            }
            
            DecodedInstruction Decode(Core::u32 opcode, Core::Address pc) override;
            bool IsValidInstruction(Core::u32 opcode) const override;
            Core::u8 GetInstructionLength(Core::u32 opcode) const override;
            
        private:
            CPU6502* cpu_;
            
            struct InstructionInfo {
                std::string mnemonic;
                AddressingMode mode;
                u8 bytes;
                u8 cycles;
                std::function<void()> handler;
            };
            
            std::array<InstructionInfo, 256> instruction_table_;
            
            void InitializeInstructionTable();
            
            // Addressing mode helpers
            Address GetEffectiveAddress(AddressingMode mode, Core::Address pc);
            u8 GetOperand8(AddressingMode mode, Core::Address pc);
            u16 GetOperand16(AddressingMode mode, Core::Address pc);
        };
        
        std::unique_ptr<CPU6502Decoder> decoder_6502_;
        
        // Instruction implementations
        void Execute_ADC(u8 operand);   // Add with carry
        void Execute_AND(u8 operand);   // Logical AND
        void Execute_ASL(Address addr); // Arithmetic shift left
        void Execute_ASL_A();           // ASL accumulator
        void Execute_BCC(s8 offset);    // Branch if carry clear
        void Execute_BCS(s8 offset);    // Branch if carry set
        void Execute_BEQ(s8 offset);    // Branch if equal
        void Execute_BIT(u8 operand);   // Bit test
        void Execute_BMI(s8 offset);    // Branch if minus
        void Execute_BNE(s8 offset);    // Branch if not equal
        void Execute_BPL(s8 offset);    // Branch if positive
        void Execute_BRK();             // Force interrupt
        void Execute_BVC(s8 offset);    // Branch if overflow clear
        void Execute_BVS(s8 offset);    // Branch if overflow set
        void Execute_CLC();             // Clear carry flag
        void Execute_CLD();             // Clear decimal flag
        void Execute_CLI();             // Clear interrupt flag
        void Execute_CLV();             // Clear overflow flag
        void Execute_CMP(u8 operand);   // Compare accumulator
        void Execute_CPX(u8 operand);   // Compare X register
        void Execute_CPY(u8 operand);   // Compare Y register
        void Execute_DEC(Address addr); // Decrement memory
        void Execute_DEX();             // Decrement X
        void Execute_DEY();             // Decrement Y
        void Execute_EOR(u8 operand);   // Exclusive OR
        void Execute_INC(Address addr); // Increment memory
        void Execute_INX();             // Increment X
        void Execute_INY();             // Increment Y
        void Execute_JMP(Address addr); // Jump
        void Execute_JSR(Address addr); // Jump to subroutine
        void Execute_LDA(u8 operand);   // Load accumulator
        void Execute_LDX(u8 operand);   // Load X register
        void Execute_LDY(u8 operand);   // Load Y register
        void Execute_LSR(Address addr); // Logical shift right
        void Execute_LSR_A();           // LSR accumulator
        void Execute_NOP();             // No operation
        void Execute_ORA(u8 operand);   // Logical OR
        void Execute_PHA();             // Push accumulator
        void Execute_PHP();             // Push processor status
        void Execute_PLA();             // Pull accumulator
        void Execute_PLP();             // Pull processor status
        void Execute_ROL(Address addr); // Rotate left
        void Execute_ROL_A();           // ROL accumulator
        void Execute_ROR(Address addr); // Rotate right
        void Execute_ROR_A();           // ROR accumulator
        void Execute_RTI();             // Return from interrupt
        void Execute_RTS();             // Return from subroutine
        void Execute_SBC(u8 operand);   // Subtract with carry
        void Execute_SEC();             // Set carry flag
        void Execute_SED();             // Set decimal flag
        void Execute_SEI();             // Set interrupt flag
        void Execute_STA(Address addr); // Store accumulator
        void Execute_STX(Address addr); // Store X register
        void Execute_STY(Address addr); // Store Y register
        void Execute_TAX();             // Transfer A to X
        void Execute_TAY();             // Transfer A to Y
        void Execute_TSX();             // Transfer SP to X
        void Execute_TXA();             // Transfer X to A
        void Execute_TXS();             // Transfer X to SP
        void Execute_TYA();             // Transfer Y to A
        
        // Illegal/undocumented instructions (commonly used by NES games)
        void Execute_LAX(u8 operand);   // Load A and X
        void Execute_SAX(Address addr); // Store A AND X
        void Execute_DCP(Address addr); // Decrement and compare
        void Execute_ISC(Address addr); // Increment and subtract with carry
        void Execute_SLO(Address addr); // Shift left and OR
        void Execute_RLA(Address addr); // Rotate left and AND
        void Execute_SRE(Address addr); // Shift right and EOR
        void Execute_RRA(Address addr); // Rotate right and add with carry
        
        // Helper functions
        void SetZeroNegativeFlags(u8 value);
        void SetCompareFlags(u8 reg, u8 operand);
        void Branch(s8 offset);
        bool PageCrossed(Address addr1, Address addr2);
        u8 CalculateBCD_ADC(u8 a, u8 operand);
        u8 CalculateBCD_SBC(u8 a, u8 operand);
        
        // Cycle-accurate timing
        void AddCycles(u8 cycles);
        void CheckPageCrossPenalty(Address base_addr, Address final_addr);
    };

} // namespace Emulator::CPU
