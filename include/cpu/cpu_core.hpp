#pragma once

#include "core/types.hpp"
#include "core/component.hpp"
#include "memory/memory.hpp"
#include <array>
#include <bitset>
#include <functional>
#include <unordered_map>

namespace Emulator::CPU {
    /**
     * @brief CPU flags register abstraction
     */
    template<typename FlagType>
    class Flags {
    public:
        using FlagStorage = FlagType;
        
        explicit Flags(FlagType initial_value = 0) : flags_(initial_value) {}
        
        void Set(FlagType flag) { flags_ |= flag; }
        void Clear(FlagType flag) { flags_ &= ~flag; }
        void Toggle(FlagType flag) { flags_ ^= flag; }
        bool Test(FlagType flag) const { return (flags_ & flag) != 0; }
        
        void SetValue(FlagType value) { flags_ = value; }
        FlagType GetValue() const { return flags_; }
        
        void SetCondition(FlagType flag, bool condition) {
            if (condition) Set(flag);
            else Clear(flag);
        }
        
    private:
        FlagType flags_;
    };
    
    /**
     * @brief Generic CPU register file
     */
    template<typename RegisterType, size_t RegisterCount>
    class RegisterFile {
    public:
        RegisterFile() { Reset(); }
        
        RegisterType& operator[](size_t index) { 
            return registers_[index % RegisterCount]; 
        }
        
        const RegisterType& operator[](size_t index) const { 
            return registers_[index % RegisterCount]; 
        }
        
        void Reset() { registers_.fill(0); }
        
        size_t GetCount() const { return RegisterCount; }
        
        const std::array<RegisterType, RegisterCount>& GetAll() const {
            return registers_;
        }
        
    private:
        std::array<RegisterType, RegisterCount> registers_;
    };
    
    /**
     * @brief Instruction decoder interface
     */
    class IInstructionDecoder {
    public:
        virtual ~IInstructionDecoder() = default;
        
        struct DecodedInstruction {
            Core::u32 opcode;
            Core::u8 length;
            Core::CycleCount cycles;
            std::string mnemonic;
            Core::InstructionHandler handler;
            
            // Operand information
            bool has_immediate = false;
            bool has_address = false;
            Core::u32 immediate_value = 0;
            Core::Address target_address = 0;
            
            // Instruction categories
            bool is_branch = false;
            bool is_jump = false;
            bool is_call = false;
            bool is_return = false;
            bool is_interrupt = false;
            bool modifies_flags = false;
            bool accesses_memory = false;
        };
        
        virtual DecodedInstruction Decode(Core::u32 opcode, Core::Address pc) = 0;
        virtual bool IsValidInstruction(Core::u32 opcode) const = 0;
        virtual Core::u8 GetInstructionLength(Core::u32 opcode) const = 0;
    };
    
    /**
     * @brief CPU execution statistics
     */
    struct CPUStats {
        Core::CycleCount total_cycles = 0;
        Core::CycleCount instruction_count = 0;
        Core::CycleCount branch_count = 0;
        Core::CycleCount cache_hits = 0;
        Core::CycleCount cache_misses = 0;
        Core::f64 instructions_per_second = 0.0;
        Core::f64 cache_hit_ratio = 0.0;
        
        void Reset() {
            total_cycles = instruction_count = branch_count = 0;
            cache_hits = cache_misses = 0;
            instructions_per_second = cache_hit_ratio = 0.0;
        }
    };
    
    /**
     * @brief Base CPU interface
     */
    class ICPUCore : public Core::Component {
    public:
        explicit ICPUCore(const std::string& name, Memory::IMemory* memory);
        virtual ~ICPUCore() = default;
        
        // Core CPU operations
        virtual void ExecuteInstruction() = 0;
        virtual void HandleInterrupt(Core::InterruptType type) = 0;
        virtual void SetPC(Core::Address address) = 0;
        virtual Core::Address GetPC() const = 0;
        
        // Stack operations
        virtual void Push8(Core::u8 value) = 0;
        virtual void Push16(Core::u16 value) = 0;
        virtual Core::u8 Pop8() = 0;
        virtual Core::u16 Pop16() = 0;
        
        // Memory access through CPU
        virtual Core::u8 ReadMemory8(Core::Address address) = 0;
        virtual Core::u16 ReadMemory16(Core::Address address) = 0;
        virtual Core::u32 ReadMemory32(Core::Address address) = 0;
        virtual void WriteMemory8(Core::Address address, Core::u8 value) = 0;
        virtual void WriteMemory16(Core::Address address, Core::u16 value) = 0;
        virtual void WriteMemory32(Core::Address address, Core::u32 value) = 0;
        
        // Execution control
        virtual void Halt() = 0;
        virtual void Resume() = 0;
        virtual bool IsHalted() const = 0;
        
        // Debugging support
        virtual void SetBreakpoint(Core::Address address) override = 0;
        virtual void ClearBreakpoint(Core::Address address) override = 0;
        virtual bool HasBreakpoint(Core::Address address) const = 0;
        virtual std::string Disassemble(Core::Address address, Core::u32 count = 1) const = 0;
        
        // Performance and statistics
        virtual const CPUStats& GetStats() const = 0;
        virtual void ResetStats() = 0;
        virtual Core::ExecutionMode GetExecutionMode() const = 0;
        virtual void SetExecutionMode(Core::ExecutionMode mode) = 0;
        
        // Register access (generic interface)
        virtual Core::u32 GetRegister(const std::string& name) const = 0;
        virtual void SetRegister(const std::string& name, Core::u32 value) = 0;
        virtual std::vector<std::string> GetRegisterNames() const = 0;
        
    protected:
        Memory::IMemory* memory_;
        CPUStats stats_;
        Core::ExecutionMode execution_mode_ = Core::ExecutionMode::INTERPRETED;
        bool halted_ = false;
        std::unordered_map<Core::Address, bool> breakpoints_;
        
        void UpdateStats();
    };
    
    /**
     * @brief Generic CPU implementation template
     */
    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    class GenericCPU : public ICPUCore {
    public:
        using RegisterFileType = RegisterFile<RegisterType, RegisterCount>;
        using FlagsType = Flags<FlagType>;
        
        explicit GenericCPU(const std::string& name, Memory::IMemory* memory,
                           std::unique_ptr<IInstructionDecoder> decoder);
        
        // ICPUCore implementation
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        Core::CycleCount Step(Core::CycleCount cycles) override;
        
        void ExecuteInstruction() override;
        void HandleInterrupt(Core::InterruptType type) override;
        void SetPC(Core::Address address) override { pc_ = address; }
        Core::Address GetPC() const override { return pc_; }
        
        void Push8(Core::u8 value) override;
        void Push16(Core::u16 value) override;
        Core::u8 Pop8() override;
        Core::u16 Pop16() override;
        
        Core::u8 ReadMemory8(Core::Address address) override;
        Core::u16 ReadMemory16(Core::Address address) override;
        Core::u32 ReadMemory32(Core::Address address) override;
        void WriteMemory8(Core::Address address, Core::u8 value) override;
        void WriteMemory16(Core::Address address, Core::u16 value) override;
        void WriteMemory32(Core::Address address, Core::u32 value) override;
        
        void Halt() override { halted_ = true; }
        void Resume() override { halted_ = false; }
        bool IsHalted() const override { return halted_; }
        
        void SetBreakpoint(Core::Address address) override;
        void ClearBreakpoint(Core::Address address) override;
        bool HasBreakpoint(Core::Address address) const override;
        std::string Disassemble(Core::Address address, Core::u32 count = 1) const override;
        
        const CPUStats& GetStats() const override { return stats_; }
        void ResetStats() override { stats_.Reset(); }
        Core::ExecutionMode GetExecutionMode() const override { return execution_mode_; }
        void SetExecutionMode(Core::ExecutionMode mode) override { execution_mode_ = mode; }
        
        bool SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        size_t GetStateSize() const override;
        
        // Register interface implementation
        Core::u32 GetRegister(const std::string& name) const override;
        void SetRegister(const std::string& name, Core::u32 value) override;
        std::vector<std::string> GetRegisterNames() const override;
        
        // Template-specific accessors
        RegisterFileType& GetRegisters() { return registers_; }
        const RegisterFileType& GetRegisters() const { return registers_; }
        FlagsType& GetFlags() { return flags_; }
        const FlagsType& GetFlags() const { return flags_; }
        
        // Stack pointer management
        void SetStackPointer(RegisterType sp) { stack_pointer_ = sp; }
        RegisterType GetStackPointer() const { return stack_pointer_; }
        
        // Interrupt management
        void SetInterruptEnabled(bool enabled) { interrupts_enabled_ = enabled; }
        bool AreInterruptsEnabled() const { return interrupts_enabled_; }
        void QueueInterrupt(Core::InterruptType type);
        
    protected:
        RegisterFileType registers_;
        FlagsType flags_;
        Core::Address pc_ = 0;
        RegisterType stack_pointer_ = 0;
        
        std::unique_ptr<IInstructionDecoder> decoder_;
        
        // Interrupt system
        bool interrupts_enabled_ = true;
        std::vector<Core::InterruptType> interrupt_queue_;
        Core::Address interrupt_vector_table_ = 0;
        
        // Instruction cache
        struct CachedInstruction {
            IInstructionDecoder::DecodedInstruction instruction;
            bool valid = false;
        };
        mutable std::unordered_map<Core::Address, CachedInstruction> instruction_cache_;
        
        // Virtual methods for CPU-specific implementations
        virtual void HandleSpecificInterrupt(Core::InterruptType type) = 0;
        virtual Core::Address GetInterruptVector(Core::InterruptType type) const = 0;
        virtual void UpdateFlags(RegisterType result) = 0;
        virtual void InitializeRegisters() = 0;
        
        // Helper methods
        IInstructionDecoder::DecodedInstruction FetchAndDecode();
        void ProcessInterrupts();
        bool CheckBreakpoint(Core::Address address) const;
    };
}
