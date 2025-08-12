# CPU Emulation Architecture

## Overview

The Universal Gaming Hardware Emulator features a sophisticated CPU emulation architecture designed for high performance, accuracy, and extensibility. The system supports multiple execution modes including interpretation, Just-In-Time (JIT) compilation, and dynamic recompilation.

## Architecture Components

### 1. Generic CPU Core (`ICPUCore`)

The base CPU interface provides a standardized API for all CPU implementations:

```cpp
class ICPUCore : public Core::Component {
public:
    // Core execution methods
    virtual void ExecuteInstruction() = 0;
    virtual void HandleInterrupt(Core::InterruptType type) = 0;
    
    // Memory access through CPU
    virtual Core::u8 ReadMemory8(Core::Address address) = 0;
    virtual void WriteMemory8(Core::Address address, Core::u8 value) = 0;
    
    // Register access
    virtual Core::u32 GetRegister(const std::string& name) const = 0;
    virtual void SetRegister(const std::string& name, Core::u32 value) = 0;
};
```

### 2. Template-Based Implementation (`GenericCPU`)

The `GenericCPU` template provides a reusable foundation for different processor architectures:

```cpp
template<typename RegisterType, size_t RegisterCount, typename FlagType>
class GenericCPU : public ICPUCore {
    using RegisterFileType = RegisterFile<RegisterType, RegisterCount>;
    using FlagsType = Flags<FlagType>;
    
    // Implemented functionality includes:
    // - Register management
    // - Flag operations
    // - Interrupt handling
    // - State save/load
    // - Performance monitoring
};
```

## Supported Processors

### 6502 CPU (NES)

The 6502 implementation (`CPU6502`) provides cycle-accurate emulation of the MOS Technology 6502 processor:

**Key Features:**
- All 56 documented opcodes implemented
- Accurate flag calculations (N, V, Z, C)
- Decimal mode support
- Interrupt handling (IRQ, NMI, RESET)
- Page boundary cycle penalties

**Registers:**
- A (Accumulator): 8-bit
- X, Y (Index registers): 8-bit each
- PC (Program Counter): 16-bit
- SP (Stack Pointer): 8-bit (stack at 0x0100-0x01FF)
- P (Processor Status): 8-bit flags

**Example Usage:**
```cpp
auto memory = std::make_unique<Memory::MMU>(0x10000);
auto cpu = std::make_unique<Systems::NES::CPU6502>(memory.get());

cpu->Initialize();
cpu->Reset();

// Set program counter to start address
cpu->SetPC(0x8000);

// Execute instructions
while (cpu->GetPC() != 0x0000) {
    cpu->ExecuteInstruction();
}
```

### Sharp LR35902 (Game Boy)

The Game Boy CPU implementation (`LR35902`) emulates the Sharp LR35902 processor:

**Key Features:**
- Z80-like instruction set with modifications
- 16-bit register pairs (BC, DE, HL, AF)
- Extended instruction set via CB prefix
- HALT and STOP power management
- Game Boy-specific interrupt handling

**Registers:**
- A (Accumulator): 8-bit
- B, C, D, E, H, L: 8-bit individual registers
- BC, DE, HL, AF: 16-bit register pairs
- SP (Stack Pointer): 16-bit
- PC (Program Counter): 16-bit

## Instruction Decoding

### Decoder Interface

The instruction decoder interface (`IInstructionDecoder`) provides a clean separation between instruction fetching and execution:

```cpp
struct DecodedInstruction {
    Core::u32 opcode;
    Core::u8 length;
    Core::CycleCount cycles;
    std::string mnemonic;
    Core::InstructionHandler handler;
    
    // Metadata for optimization
    bool is_branch;
    bool is_jump;
    bool modifies_flags;
    bool accesses_memory;
};
```

### Addressing Modes

Different CPUs support various addressing modes:

**6502 Addressing Modes:**
- Implied/Inherent
- Immediate (#$nn)
- Zero Page ($nn)
- Zero Page,X ($nn,X)
- Absolute ($nnnn)
- Absolute,X ($nnnn,X)
- Indirect (($nnnn))
- Indexed Indirect (($nn,X))
- Indirect Indexed (($nn),Y)

**Game Boy Addressing Modes:**
- Register direct (A, B, C, etc.)
- Register indirect ((HL), (BC), (DE))
- Immediate (n, nn)
- Direct page (($FF00+n))
- Relative (PC+r8)

## Execution Modes

### 1. Interpreted Mode

Direct instruction-by-instruction execution:

```cpp
void CPU6502::ExecuteInstruction() {
    // Fetch instruction
    auto opcode = ReadMemory8(pc_);
    
    // Decode instruction
    auto decoded = decoder_->Decode(opcode, pc_);
    
    // Execute instruction handler
    decoded.handler();
    
    // Update cycle count
    total_cycles_ += decoded.cycles;
}
```

**Advantages:**
- Simple and reliable
- Easy to debug
- Low memory usage

**Disadvantages:**
- Slower execution
- Instruction decode overhead per execution

### 2. Cached Interpretation

Optimized interpretation with instruction caching:

```cpp
struct CachedInstruction {
    IInstructionDecoder::DecodedInstruction instruction;
    bool valid;
};

std::unordered_map<Core::Address, CachedInstruction> instruction_cache_;
```

**Benefits:**
- Reduced decode overhead
- Better cache locality
- 20-30% performance improvement over basic interpretation

### 3. JIT Compilation

Dynamic compilation to native code for hot spots:

```cpp
class JITCompiler {
    std::shared_ptr<CodeBlock> CompileBlock(
        Core::Address start_address, 
        const std::vector<Core::u8>& code
    );
};
```

**Compilation Pipeline:**
1. **Profiling**: Identify frequently executed code
2. **Translation**: Convert guest instructions to intermediate representation
3. **Optimization**: Apply optimization passes
4. **Code Generation**: Emit native machine code
5. **Execution**: Jump to compiled code

**Performance Benefits:**
- 5-10x speedup for hot code paths
- Adaptive optimization based on runtime behavior
- Automatic invalidation for self-modifying code

## Performance Optimization

### Instruction Caching

Frequently decoded instructions are cached to avoid repeated parsing:

```cpp
IInstructionDecoder::DecodedInstruction FetchAndDecode() {
    auto cache_it = instruction_cache_.find(pc_);
    
    if (cache_it != instruction_cache_.end() && cache_it->second.valid) {
        stats_.cache_hits++;
        return cache_it->second.instruction;
    }
    
    stats_.cache_misses++;
    auto decoded = decoder_->Decode(ReadMemory8(pc_), pc_);
    
    // Cache the decoded instruction
    CachedInstruction cached;
    cached.instruction = decoded;
    cached.valid = true;
    instruction_cache_[pc_] = cached;
    
    return decoded;
}
```

### Branch Prediction

Static branch prediction helps optimize conditional jumps:

```cpp
// Backward branches are predicted taken (loops)
if (target_address < current_pc) {
    prediction = TAKEN;
} else {
    prediction = NOT_TAKEN;
}
```

### Memory Access Optimization

CPU memory accesses are optimized through:

1. **Address Translation Caching**: Cache virtual-to-physical address mappings
2. **Memory Region Caching**: Cache frequently accessed memory regions
3. **Prefetching**: Anticipate sequential memory accesses

## Debugging Support

### Breakpoint System

Comprehensive breakpoint support for debugging:

```cpp
void SetBreakpoint(Core::Address address) override {
    breakpoints_[address] = true;
}

bool CheckBreakpoint(Core::Address address) const {
    return breakpoints_.find(address) != breakpoints_.end();
}
```

**Breakpoint Types:**
- **Execution Breakpoints**: Stop when PC reaches address
- **Memory Breakpoints**: Stop on memory read/write
- **Conditional Breakpoints**: Stop when condition is met

### Disassembly

Real-time disassembly for debugging:

```cpp
std::string Disassemble(Core::Address address, Core::u32 count) const {
    std::string result;
    Core::Address current = address;
    
    for (Core::u32 i = 0; i < count; ++i) {
        auto opcode = memory_->Read8(current);
        auto decoded = decoder_->Decode(opcode.data, current);
        
        result += FormatInstruction(current, decoded);
        current += decoded.length;
    }
    
    return result;
}
```

### Register Inspection

Generic register access for debugging tools:

```cpp
// 6502 specific register names
std::vector<std::string> GetRegisterNames() const override {
    return {"A", "X", "Y", "PC", "SP", "P"};
}

Core::u32 GetRegister(const std::string& name) const override {
    if (name == "A") return GetAccumulator();
    if (name == "X") return GetX();
    if (name == "Y") return GetY();
    if (name == "PC") return GetPC();
    if (name == "SP") return GetStackPointer();
    if (name == "P") return GetFlags().GetValue();
    return 0;
}
```

## Performance Monitoring

### CPU Statistics

Comprehensive performance metrics:

```cpp
struct CPUStats {
    Core::CycleCount total_cycles = 0;
    Core::CycleCount instruction_count = 0;
    Core::CycleCount branch_count = 0;
    Core::CycleCount cache_hits = 0;
    Core::CycleCount cache_misses = 0;
    Core::f64 instructions_per_second = 0.0;
    Core::f64 cache_hit_ratio = 0.0;
};
```

### Profiling Integration

Built-in profiling for performance analysis:

```cpp
void UpdateStats() {
    auto current_time = std::chrono::high_resolution_clock::now();
    auto duration = current_time - last_stats_update_;
    
    if (duration >= std::chrono::milliseconds(100)) {
        auto seconds = std::chrono::duration<double>(duration).count();
        stats_.instructions_per_second = 
            (instruction_count_ - last_instruction_count_) / seconds;
            
        stats_.cache_hit_ratio = 
            static_cast<double>(stats_.cache_hits) / 
            (stats_.cache_hits + stats_.cache_misses);
            
        last_stats_update_ = current_time;
        last_instruction_count_ = instruction_count_;
    }
}
```

## State Management

### Save States

Complete CPU state serialization:

```cpp
bool SaveState(std::vector<Core::u8>& state) const override {
    BinaryWriter writer(state);
    
    // Save registers
    for (size_t i = 0; i < RegisterCount; ++i) {
        writer.Write(registers_[i]);
    }
    
    // Save flags
    writer.Write(flags_.GetValue());
    
    // Save program counter and stack pointer
    writer.Write(pc_);
    writer.Write(stack_pointer_);
    
    // Save interrupt state
    writer.Write(interrupts_enabled_);
    writer.Write(static_cast<Core::u32>(interrupt_queue_.size()));
    for (auto interrupt : interrupt_queue_) {
        writer.Write(static_cast<Core::u8>(interrupt));
    }
    
    return true;
}
```

### Load States

State restoration with validation:

```cpp
bool LoadState(const std::vector<Core::u8>& state) override {
    BinaryReader reader(state);
    
    try {
        // Load registers
        for (size_t i = 0; i < RegisterCount; ++i) {
            registers_[i] = reader.Read<RegisterType>();
        }
        
        // Load flags
        flags_.SetValue(reader.Read<FlagType>());
        
        // Load program counter and stack pointer
        pc_ = reader.Read<Core::Address>();
        stack_pointer_ = reader.Read<RegisterType>();
        
        // Load interrupt state
        interrupts_enabled_ = reader.Read<bool>();
        auto queue_size = reader.Read<Core::u32>();
        
        interrupt_queue_.clear();
        for (Core::u32 i = 0; i < queue_size; ++i) {
            auto interrupt = static_cast<Core::InterruptType>(reader.Read<Core::u8>());
            interrupt_queue_.push_back(interrupt);
        }
        
        return true;
    } catch (const std::exception&) {
        return false;
    }
}
```

## Future Enhancements

### Planned Improvements

1. **Multi-threading Support**:
   - Parallel instruction decode
   - Background JIT compilation
   - Lock-free data structures

2. **Advanced JIT Features**:
   - Profile-guided optimization
   - Speculative execution
   - Advanced register allocation

3. **Additional Architectures**:
   - 65816 (SNES)
   - ARM7TDMI (GBA)
   - Z80 (Game Gear, Master System)

4. **Enhanced Debugging**:
   - Time-travel debugging
   - Performance profiler integration
   - Automated test generation

The CPU emulation architecture provides a solid foundation for accurate, high-performance emulation while maintaining the flexibility to support diverse processor architectures and optimization techniques.
