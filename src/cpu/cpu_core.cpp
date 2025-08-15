#include "cpu/cpu_core.hpp"
#include "memory/memory.hpp"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstring>

namespace Emulator::CPU {

    //==============================================
    // ICPUCore Implementation
    //==============================================
    
    ICPUCore::ICPUCore(const std::string& name, Memory::IMemory* memory)
        : Core::Component(name), memory_(memory) {
    }
    
    void ICPUCore::UpdateStats() {
        stats_.total_cycles++;
        stats_.instruction_count++;
        
        // Calculate cache hit ratio
        if (stats_.cache_hits + stats_.cache_misses > 0) {
            stats_.cache_hit_ratio = static_cast<Core::f64>(stats_.cache_hits) / 
                                   static_cast<Core::f64>(stats_.cache_hits + stats_.cache_misses);
        }
    }

    //==============================================
    // GenericCPU Template Implementation
    //==============================================
    
    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    GenericCPU<RegisterType, RegisterCount, FlagType>::GenericCPU(
        const std::string& name, 
        Memory::IMemory* memory,
        std::unique_ptr<IInstructionDecoder> decoder)
        : ICPUCore(name, memory), decoder_(std::move(decoder)) {
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    bool GenericCPU<RegisterType, RegisterCount, FlagType>::Initialize() {
        if (!Component::Initialize()) {
            return false;
        }
        
        registers_.Reset();
        flags_.SetValue(0);
        pc_ = 0;
        stack_pointer_ = 0;
        halted_ = false;
        interrupts_enabled_ = true;
        interrupt_queue_.clear();
        instruction_cache_.clear();
        stats_.Reset();
        breakpoints_.clear();
        
        InitializeRegisters();
        
        return true;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::Reset() {
        Component::Reset();
        Initialize();
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::Shutdown() {
        instruction_cache_.clear();
        interrupt_queue_.clear();
        Component::Shutdown();
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    Core::CycleCount GenericCPU<RegisterType, RegisterCount, FlagType>::Step(Core::CycleCount cycles) {
        Core::CycleCount cycles_executed = 0;
        
        while (cycles_executed < cycles && !halted_) {
            ProcessInterrupts();
            ExecuteInstruction();
            cycles_executed++;
            UpdateStats();
        }
        
        return cycles_executed;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::ExecuteInstruction() {
        if (halted_) return;
        
        // Check for breakpoint
        if (CheckBreakpoint(pc_)) {
            halted_ = true;
            return;
        }
        
        // Fetch and decode instruction
        auto decoded = FetchAndDecode();
        
        // Execute instruction
        if (decoded.handler) {
            // Update PC before execution (some instructions modify PC)
            Core::Address old_pc [[maybe_unused]] = pc_;
            pc_ += decoded.length;
            
            // Execute the instruction
            decoded.handler();
            
            // Update flags if instruction modifies them
            if (decoded.modifies_flags) {
                // This is handled by specific CPU implementations
            }
        }
        
        stats_.total_cycles += decoded.cycles;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::HandleInterrupt(Core::InterruptType type) {
        if (interrupts_enabled_) {
            QueueInterrupt(type);
        }
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::Push8(Core::u8 value) {
        WriteMemory8(static_cast<Core::Address>(stack_pointer_), value);
        stack_pointer_--;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::Push16(Core::u16 value) {
        Push8(static_cast<Core::u8>(value >> 8));   // High byte first
        Push8(static_cast<Core::u8>(value & 0xFF)); // Low byte second
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    Core::u8 GenericCPU<RegisterType, RegisterCount, FlagType>::Pop8() {
        stack_pointer_++;
        return ReadMemory8(static_cast<Core::Address>(stack_pointer_));
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    Core::u16 GenericCPU<RegisterType, RegisterCount, FlagType>::Pop16() {
        Core::u8 low = Pop8();   // Low byte first
        Core::u8 high = Pop8();  // High byte second
        return (static_cast<Core::u16>(high) << 8) | low;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    Core::u8 GenericCPU<RegisterType, RegisterCount, FlagType>::ReadMemory8(Core::Address address) {
        if (!memory_) return 0;
        auto result = memory_->Read8(address);
        return result.success ? static_cast<Core::u8>(result.data) : 0;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    Core::u16 GenericCPU<RegisterType, RegisterCount, FlagType>::ReadMemory16(Core::Address address) {
        if (!memory_) return 0;
        auto low_result = memory_->Read8(address);
        auto high_result = memory_->Read8(address + 1);
        if (!low_result.success || !high_result.success) return 0;
        
        Core::u8 low = static_cast<Core::u8>(low_result.data);
        Core::u8 high = static_cast<Core::u8>(high_result.data);
        return (static_cast<Core::u16>(high) << 8) | low;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    Core::u32 GenericCPU<RegisterType, RegisterCount, FlagType>::ReadMemory32(Core::Address address) {
        if (!memory_) return 0;
        Core::u16 low = ReadMemory16(address);
        Core::u16 high = ReadMemory16(address + 2);
        return (static_cast<Core::u32>(high) << 16) | low;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::WriteMemory8(Core::Address address, Core::u8 value) {
        if (memory_) {
            memory_->Write8(address, value);
        }
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::WriteMemory16(Core::Address address, Core::u16 value) {
        if (memory_) {
            memory_->Write8(address, static_cast<Core::u8>(value & 0xFF));
            memory_->Write8(address + 1, static_cast<Core::u8>(value >> 8));
        }
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::WriteMemory32(Core::Address address, Core::u32 value) {
        WriteMemory16(address, static_cast<Core::u16>(value & 0xFFFF));
        WriteMemory16(address + 2, static_cast<Core::u16>(value >> 16));
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::SetBreakpoint(Core::Address address) {
        breakpoints_[address] = true;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::ClearBreakpoint(Core::Address address) {
        breakpoints_.erase(address);
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    bool GenericCPU<RegisterType, RegisterCount, FlagType>::HasBreakpoint(Core::Address address) const {
        return breakpoints_.find(address) != breakpoints_.end();
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    std::string GenericCPU<RegisterType, RegisterCount, FlagType>::Disassemble(Core::Address address, Core::u32 count) const {
        std::stringstream ss;
        
        for (Core::u32 i = 0; i < count; ++i) {
            // Use const memory access for disassembly
            Core::u32 opcode = 0;
            if (memory_) {
                auto result = memory_->Read8(address);
                opcode = result.success ? static_cast<Core::u32>(result.data) : 0;
            }
            
            if (decoder_) {
                auto decoded = decoder_->Decode(opcode, address);
                ss << std::hex << std::setw(4) << std::setfill('0') << address 
                   << ": " << std::setw(2) << opcode 
                   << " " << decoded.mnemonic << std::endl;
                address += decoded.length;
            } else {
                ss << std::hex << std::setw(4) << std::setfill('0') << address 
                   << ": " << std::setw(2) << opcode << " ???" << std::endl;
                address++;
            }
        }
        
        return ss.str();
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    bool GenericCPU<RegisterType, RegisterCount, FlagType>::SaveState(std::vector<Core::u8>& state) const {
        size_t required_size = GetStateSize();
        state.resize(required_size);
        
        size_t offset = 0;
        
        // Save registers
        const auto& regs = registers_.GetAll();
        memcpy(&state[offset], regs.data(), regs.size() * sizeof(RegisterType));
        offset += regs.size() * sizeof(RegisterType);
        
        // Save flags
        FlagType flags_value = flags_.GetValue();
        memcpy(&state[offset], &flags_value, sizeof(FlagType));
        offset += sizeof(FlagType);
        
        // Save PC
        memcpy(&state[offset], &pc_, sizeof(pc_));
        offset += sizeof(pc_);
        
        // Save stack pointer
        memcpy(&state[offset], &stack_pointer_, sizeof(stack_pointer_));
        offset += sizeof(stack_pointer_);
        
        // Save other state
        memcpy(&state[offset], &halted_, sizeof(halted_));
        offset += sizeof(halted_);
        
        memcpy(&state[offset], &interrupts_enabled_, sizeof(interrupts_enabled_));
        offset += sizeof(interrupts_enabled_);
        
        return true;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    bool GenericCPU<RegisterType, RegisterCount, FlagType>::LoadState(const std::vector<Core::u8>& state) {
        if (state.size() != GetStateSize()) {
            return false;
        }
        
        size_t offset = 0;
        
        // Load registers
        memcpy(const_cast<RegisterType*>(registers_.GetAll().data()), 
                   &state[offset], RegisterCount * sizeof(RegisterType));
        offset += RegisterCount * sizeof(RegisterType);
        
        // Load flags
        FlagType flags_value;
        memcpy(&flags_value, &state[offset], sizeof(FlagType));
        flags_.SetValue(flags_value);
        offset += sizeof(FlagType);
        
        // Load PC
        memcpy(&pc_, &state[offset], sizeof(pc_));
        offset += sizeof(pc_);
        
        // Load stack pointer
        memcpy(&stack_pointer_, &state[offset], sizeof(stack_pointer_));
        offset += sizeof(stack_pointer_);
        
        // Load other state
        memcpy(&halted_, &state[offset], sizeof(halted_));
        offset += sizeof(halted_);
        
        memcpy(&interrupts_enabled_, &state[offset], sizeof(interrupts_enabled_));
        offset += sizeof(interrupts_enabled_);
        
        return true;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    size_t GenericCPU<RegisterType, RegisterCount, FlagType>::GetStateSize() const {
        return RegisterCount * sizeof(RegisterType) + 
               sizeof(FlagType) + 
               sizeof(pc_) + 
               sizeof(stack_pointer_) + 
               sizeof(halted_) + 
               sizeof(interrupts_enabled_);
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::QueueInterrupt(Core::InterruptType type) {
        interrupt_queue_.push_back(type);
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    typename IInstructionDecoder::DecodedInstruction 
    GenericCPU<RegisterType, RegisterCount, FlagType>::FetchAndDecode() {
        // Check instruction cache first
        auto cache_it = instruction_cache_.find(pc_);
        if (cache_it != instruction_cache_.end() && cache_it->second.valid) {
            stats_.cache_hits++;
            return cache_it->second.instruction;
        }
        
        stats_.cache_misses++;
        
        // Fetch opcode
        Core::u32 opcode = 0;
        if (memory_) {
            auto result = memory_->Read8(pc_);
            opcode = result.success ? static_cast<Core::u32>(result.data) : 0;
        }
        
        // Decode instruction
        IInstructionDecoder::DecodedInstruction decoded;
        if (decoder_) {
            decoded = decoder_->Decode(opcode, pc_);
        } else {
            // Default fallback
            decoded.opcode = opcode;
            decoded.length = 1;
            decoded.cycles = 1;
            decoded.mnemonic = "NOP";
            decoded.handler = nullptr;
        }
        
        // Cache the decoded instruction
        instruction_cache_[pc_] = {decoded, true};
        
        return decoded;
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::ProcessInterrupts() {
        if (!interrupts_enabled_ || interrupt_queue_.empty()) {
            return;
        }
        
        // Process the first interrupt in queue
        Core::InterruptType type = interrupt_queue_.front();
        interrupt_queue_.erase(interrupt_queue_.begin());
        
        // Handle the specific interrupt
        HandleSpecificInterrupt(type);
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    bool GenericCPU<RegisterType, RegisterCount, FlagType>::CheckBreakpoint(Core::Address address) const {
        return HasBreakpoint(address);
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    Core::u32 GenericCPU<RegisterType, RegisterCount, FlagType>::GetRegister(const std::string& name) const {
        // Generic register access by index
        if (name.size() >= 2 && name[0] == 'R') {
            try {
                size_t index = std::stoul(name.substr(1));
                if (index < RegisterCount) {
                    return static_cast<Core::u32>(registers_[index]);
                }
            } catch (...) {
                // Invalid register name
            }
        }
        
        // Special registers
        if (name == "PC") return static_cast<Core::u32>(pc_);
        if (name == "SP") return static_cast<Core::u32>(stack_pointer_);
        if (name == "FLAGS") return static_cast<Core::u32>(flags_.GetValue());
        
        return 0; // Unknown register
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    void GenericCPU<RegisterType, RegisterCount, FlagType>::SetRegister(const std::string& name, Core::u32 value) {
        // Generic register access by index
        if (name.size() >= 2 && name[0] == 'R') {
            try {
                size_t index = std::stoul(name.substr(1));
                if (index < RegisterCount) {
                    registers_[index] = static_cast<RegisterType>(value);
                    return;
                }
            } catch (...) {
                // Invalid register name
            }
        }
        
        // Special registers
        if (name == "PC") { pc_ = static_cast<Core::Address>(value); return; }
        if (name == "SP") { stack_pointer_ = static_cast<RegisterType>(value); return; }
        if (name == "FLAGS") { flags_.SetValue(static_cast<FlagType>(value)); return; }
    }

    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    std::vector<std::string> GenericCPU<RegisterType, RegisterCount, FlagType>::GetRegisterNames() const {
        std::vector<std::string> names;
        
        // Generic registers
        for (size_t i = 0; i < RegisterCount; ++i) {
            names.push_back("R" + std::to_string(i));
        }
        
        // Special registers
        names.push_back("PC");
        names.push_back("SP");
        names.push_back("FLAGS");
        
        return names;
    }

    //==============================================
    // Template Explicit Instantiations
    //==============================================
    
    // Common CPU configurations
    template class GenericCPU<Core::u8, 3, Core::u8>;   // 6502-style (A, X, Y registers)
    template class GenericCPU<Core::u16, 3, Core::u8>;  // NES 6502 (16-bit registers)
    template class GenericCPU<Core::u16, 6, Core::u8>;  // LR35902-style (AF, BC, DE, HL, SP, PC registers)
    template class GenericCPU<Core::u16, 8, Core::u8>;  // GameBoy LR35902 (8 registers total)
    template class GenericCPU<Core::u32, 16, Core::u32>; // Modern 32-bit CPU
    template class GenericCPU<Core::u64, 32, Core::u64>; // Modern 64-bit CPU

} // namespace Emulator::CPU
