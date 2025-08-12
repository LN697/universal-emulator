#pragma once

#include "core/types.hpp"
#include "memory/memory.hpp"
#include "jit/advanced_dynarec.hpp"
#include <functional>
#include <unordered_map>
#include <vector>
#include <memory>
#include <atomic>
#include <chrono>
#include <bitset>

namespace Emulator::CPU {
    /**
     * @brief CPU execution modes for different accuracy/performance tradeoffs
     */
    enum class ExecutionMode : u8 {
        INTERPRETER,           // Pure interpretation for maximum accuracy
        CACHED_INTERPRETER,    // Instruction caching for better performance
        THREADED_INTERPRETER,  // Threaded code interpretation
        BASIC_DYNAREC,        // Simple dynamic recompilation
        OPTIMIZING_DYNAREC,   // Advanced dynamic recompilation with optimizations
        CYCLE_ACCURATE,       // Cycle-accurate emulation
        TIMING_ACCURATE,      // Timing-accurate but not necessarily cycle-accurate
        FAST_FORWARD          // Maximum speed, minimal accuracy
    };

    /**
     * @brief CPU state flags for detailed execution control
     */
    enum class CPUState : u32 {
        RUNNING = 1 << 0,
        HALTED = 1 << 1,
        WAITING_FOR_INTERRUPT = 1 << 2,
        SINGLE_STEP = 1 << 3,
        BREAKPOINT_HIT = 1 << 4,
        EXCEPTION_PENDING = 1 << 5,
        DMA_ACTIVE = 1 << 6,
        TRACE_ENABLED = 1 << 7,
        PROFILING_ENABLED = 1 << 8,
        JIT_COMPILATION_ACTIVE = 1 << 9
    };

    /**
     * @brief Advanced CPU timing model
     */
    struct TimingModel {
        // Basic instruction timing
        CycleCount base_cycle_time = 1;
        CycleCount memory_access_penalty = 0;
        CycleCount branch_penalty = 1;
        CycleCount cache_miss_penalty = 10;
        
        // Pipeline characteristics
        u8 pipeline_depth = 1;
        u8 issue_width = 1;
        bool has_branch_prediction = false;
        bool has_out_of_order_execution = false;
        
        // Memory hierarchy
        struct CacheLevel {
            u32 size = 0;
            u32 line_size = 64;
            CycleCount hit_latency = 1;
            CycleCount miss_latency = 10;
        };
        
        std::vector<CacheLevel> cache_levels;
        CycleCount dram_latency = 100;
        
        CycleCount CalculateExecutionTime(const IRInstruction& instr, bool cache_hit = true) const;
    };

    /**
     * @brief CPU performance counters for detailed analysis
     */
    struct PerformanceCounters {
        // Execution statistics
        u64 instructions_executed = 0;
        u64 cycles_executed = 0;
        u64 branches_taken = 0;
        u64 branches_not_taken = 0;
        u64 branch_mispredictions = 0;
        
        // Memory statistics
        u64 memory_reads = 0;
        u64 memory_writes = 0;
        u64 cache_hits = 0;
        u64 cache_misses = 0;
        
        // Pipeline statistics
        u64 pipeline_stalls = 0;
        u64 data_hazards = 0;
        u64 control_hazards = 0;
        u64 structural_hazards = 0;
        
        // JIT statistics
        u64 jit_compilations = 0;
        u64 jit_executions = 0;
        u64 deoptimizations = 0;
        
        // Timing
        std::chrono::nanoseconds execution_time{0};
        f64 instructions_per_second = 0.0;
        f64 cycles_per_instruction = 0.0;
        
        void Reset();
        void UpdateDerivedMetrics();
        std::string GenerateReport() const;
    };

    /**
     * @brief Advanced breakpoint system
     */
    class BreakpointManager {
    public:
        enum class BreakpointType : u8 {
            EXECUTION,          // Break on instruction execution
            MEMORY_READ,        // Break on memory read
            MEMORY_WRITE,       // Break on memory write
            MEMORY_ACCESS,      // Break on any memory access
            REGISTER_CHANGE,    // Break on register modification
            CONDITION,          // Break on custom condition
            TRACE,              // Log without breaking
            COUNT               // Break after N hits
        };
        
        struct Breakpoint {
            u32 id;
            BreakpointType type;
            Address address;
            u32 size = 1;
            bool enabled = true;
            u32 hit_count = 0;
            u32 ignore_count = 0;
            std::function<bool()> condition;
            std::function<void(const Breakpoint&)> callback;
            std::string description;
        };
        
        u32 AddBreakpoint(BreakpointType type, Address address, u32 size = 1);
        void RemoveBreakpoint(u32 id);
        void EnableBreakpoint(u32 id, bool enable);
        void SetBreakpointCondition(u32 id, std::function<bool()> condition);
        void SetBreakpointCallback(u32 id, std::function<void(const Breakpoint&)> callback);
        
        bool CheckBreakpoints(BreakpointType type, Address address, u32 size = 1);
        std::vector<Breakpoint> GetActiveBreakpoints() const;
        void ClearAllBreakpoints();
        
    private:
        std::unordered_map<u32, Breakpoint> breakpoints_;
        std::atomic<u32> next_id_{1};
        mutable std::shared_mutex mutex_;
    };

    /**
     * @brief CPU trace system for debugging and analysis
     */
    class CPUTracer {
    public:
        struct TraceEntry {
            Address pc;
            u32 instruction;
            std::vector<u32> register_values;
            std::vector<std::pair<Address, u32>> memory_accesses;
            CycleCount cycles;
            std::chrono::nanoseconds timestamp;
            std::string disassembly;
        };
        
        void EnableTracing(bool enable);
        void SetTraceBuffer(u32 max_entries);
        void AddTraceEntry(const TraceEntry& entry);
        void ClearTrace();
        
        std::vector<TraceEntry> GetTrace() const;
        void SaveTrace(const std::string& filename) const;
        void LoadTrace(const std::string& filename);
        
        // Trace analysis
        std::vector<Address> FindHotSpots(u32 threshold = 1000) const;
        std::vector<std::pair<Address, Address>> FindFunctionCalls() const;
        f64 CalculateBranchPredictionAccuracy() const;
        
    private:
        std::vector<TraceEntry> trace_buffer_;
        u32 max_entries_ = 10000;
        u32 current_index_ = 0;
        bool tracing_enabled_ = false;
        bool circular_buffer_ = true;
        mutable std::mutex mutex_;
    };

    /**
     * @brief Enhanced CPU interface with modern emulation features
     */
    class IAdvancedCPU {
    public:
        virtual ~IAdvancedCPU() = default;
        
        // Core execution
        virtual void Reset() = 0;
        virtual void Step() = 0;
        virtual void Execute(u64 cycles) = 0;
        virtual void ExecuteUntil(Address address) = 0;
        virtual void ExecuteFor(std::chrono::nanoseconds duration) = 0;
        
        // State management
        virtual void SetState(CPUState state, bool value) = 0;
        virtual bool GetState(CPUState state) const = 0;
        virtual void SaveState(std::vector<u8>& state_data) const = 0;
        virtual void LoadState(const std::vector<u8>& state_data) = 0;
        
        // Execution mode control
        virtual void SetExecutionMode(ExecutionMode mode) = 0;
        virtual ExecutionMode GetExecutionMode() const = 0;
        virtual bool SupportsExecutionMode(ExecutionMode mode) const = 0;
        
        // Register access
        virtual u32 GetRegister(u32 reg_id) const = 0;
        virtual void SetRegister(u32 reg_id, u32 value) = 0;
        virtual u32 GetRegisterCount() const = 0;
        virtual std::string GetRegisterName(u32 reg_id) const = 0;
        virtual std::vector<u32> GetAllRegisters() const = 0;
        
        // Program counter and stack
        virtual Address GetPC() const = 0;
        virtual void SetPC(Address address) = 0;
        virtual Address GetStackPointer() const = 0;
        virtual void SetStackPointer(Address address) = 0;
        
        // Flags and status
        virtual u32 GetFlags() const = 0;
        virtual void SetFlags(u32 flags) = 0;
        virtual bool GetFlag(u32 flag_bit) const = 0;
        virtual void SetFlag(u32 flag_bit, bool value) = 0;
        
        // Interrupts
        virtual void TriggerInterrupt(Core::InterruptType type) = 0;
        virtual void SetInterruptHandler(Core::InterruptType type, Address handler) = 0;
        virtual bool IsInterruptPending() const = 0;
        virtual void EnableInterrupts(bool enable) = 0;
        
        // Memory interface
        virtual void SetMemory(Memory::IMemory* memory) = 0;
        virtual Memory::IMemory* GetMemory() const = 0;
        
        // JIT compilation
        virtual void EnableJIT(bool enable) = 0;
        virtual bool IsJITEnabled() const = 0;
        virtual void SetJITThreshold(u32 threshold) = 0;
        virtual void InvalidateJITCache(Address start, Address end) = 0;
        
        // Performance monitoring
        virtual PerformanceCounters GetPerformanceCounters() const = 0;
        virtual void ResetPerformanceCounters() = 0;
        virtual void SetTimingModel(const TimingModel& model) = 0;
        
        // Debugging support
        virtual BreakpointManager& GetBreakpointManager() = 0;
        virtual CPUTracer& GetTracer() = 0;
        virtual std::string Disassemble(Address address, u32 count = 1) const = 0;
        virtual std::string GetStateString() const = 0;
        
        // Callbacks and hooks
        virtual void SetInstructionCallback(std::function<void(Address, u32)> callback) = 0;
        virtual void SetMemoryAccessCallback(std::function<void(Address, u32, bool)> callback) = 0;
        virtual void SetInterruptCallback(std::function<void(Core::InterruptType)> callback) = 0;
        
        // CPU-specific features
        virtual std::string GetCPUName() const = 0;
        virtual std::string GetArchitecture() const = 0;
        virtual u32 GetClockSpeed() const = 0;
        virtual void SetClockSpeed(u32 hz) = 0;
        
        // Advanced features
        virtual bool SupportsOutOfOrderExecution() const = 0;
        virtual bool SupportsBranchPrediction() const = 0;
        virtual bool SupportsVectorInstructions() const = 0;
        virtual u32 GetCacheLineSize() const = 0;
    };

    /**
     * @brief Template-based CPU implementation with modern features
     */
    template<typename RegisterType, u32 RegisterCount, typename AddressType = u16>
    class ModernCPU : public IAdvancedCPU {
    public:
        using RegType = RegisterType;
        using AddrType = AddressType;
        static constexpr u32 NUM_REGISTERS = RegisterCount;
        
        ModernCPU(const std::string& name, Memory::IMemory* memory);
        virtual ~ModernCPU() = default;
        
        // IAdvancedCPU implementation
        void Reset() override;
        void Step() override;
        void Execute(u64 cycles) override;
        void ExecuteUntil(Address address) override;
        void ExecuteFor(std::chrono::nanoseconds duration) override;
        
        void SetState(CPUState state, bool value) override;
        bool GetState(CPUState state) const override;
        void SaveState(std::vector<u8>& state_data) const override;
        void LoadState(const std::vector<u8>& state_data) override;
        
        void SetExecutionMode(ExecutionMode mode) override;
        ExecutionMode GetExecutionMode() const override;
        bool SupportsExecutionMode(ExecutionMode mode) const override;
        
        u32 GetRegister(u32 reg_id) const override;
        void SetRegister(u32 reg_id, u32 value) override;
        u32 GetRegisterCount() const override { return NUM_REGISTERS; }
        std::string GetRegisterName(u32 reg_id) const override;
        std::vector<u32> GetAllRegisters() const override;
        
        Address GetPC() const override { return static_cast<Address>(pc_); }
        void SetPC(Address address) override { pc_ = static_cast<AddrType>(address); }
        Address GetStackPointer() const override;
        void SetStackPointer(Address address) override;
        
        u32 GetFlags() const override { return flags_; }
        void SetFlags(u32 flags) override { flags_ = flags; }
        bool GetFlag(u32 flag_bit) const override;
        void SetFlag(u32 flag_bit, bool value) override;
        
        void TriggerInterrupt(Core::InterruptType type) override;
        void SetInterruptHandler(Core::InterruptType type, Address handler) override;
        bool IsInterruptPending() const override;
        void EnableInterrupts(bool enable) override;
        
        void SetMemory(Memory::IMemory* memory) override { memory_ = memory; }
        Memory::IMemory* GetMemory() const override { return memory_; }
        
        void EnableJIT(bool enable) override;
        bool IsJITEnabled() const override { return jit_enabled_; }
        void SetJITThreshold(u32 threshold) override;
        void InvalidateJITCache(Address start, Address end) override;
        
        PerformanceCounters GetPerformanceCounters() const override { return performance_counters_; }
        void ResetPerformanceCounters() override;
        void SetTimingModel(const TimingModel& model) override { timing_model_ = model; }
        
        BreakpointManager& GetBreakpointManager() override { return breakpoint_manager_; }
        CPUTracer& GetTracer() override { return tracer_; }
        std::string Disassemble(Address address, u32 count = 1) const override;
        std::string GetStateString() const override;
        
        void SetInstructionCallback(std::function<void(Address, u32)> callback) override;
        void SetMemoryAccessCallback(std::function<void(Address, u32, bool)> callback) override;
        void SetInterruptCallback(std::function<void(Core::InterruptType)> callback) override;
        
        std::string GetCPUName() const override { return cpu_name_; }
        std::string GetArchitecture() const override;
        u32 GetClockSpeed() const override { return clock_speed_hz_; }
        void SetClockSpeed(u32 hz) override { clock_speed_hz_ = hz; }
        
        bool SupportsOutOfOrderExecution() const override { return false; }
        bool SupportsBranchPrediction() const override { return timing_model_.has_branch_prediction; }
        bool SupportsVectorInstructions() const override { return false; }
        u32 GetCacheLineSize() const override;
        
    protected:
        // CPU state
        std::array<RegisterType, NUM_REGISTERS> registers_;
        AddrType pc_ = 0;
        u32 flags_ = 0;
        u32 cpu_state_ = static_cast<u32>(CPUState::RUNNING);
        
        // Memory and timing
        Memory::IMemory* memory_;
        TimingModel timing_model_;
        u32 clock_speed_hz_ = 1000000; // 1 MHz default
        
        // Execution tracking
        u64 total_cycles_ = 0;
        CycleCount cycles_this_instruction_ = 0;
        std::chrono::high_resolution_clock::time_point execution_start_;
        
        // JIT compilation
        std::unique_ptr<JIT::AdvancedDynamicRecompiler> jit_compiler_;
        bool jit_enabled_ = false;
        u32 jit_threshold_ = 100;
        
        // Performance monitoring
        mutable PerformanceCounters performance_counters_;
        
        // Debugging and analysis
        BreakpointManager breakpoint_manager_;
        CPUTracer tracer_;
        
        // Callbacks
        std::function<void(Address, u32)> instruction_callback_;
        std::function<void(Address, u32, bool)> memory_callback_;
        std::function<void(Core::InterruptType)> interrupt_callback_;
        
        // Interrupt handling
        std::bitset<32> pending_interrupts_;
        std::unordered_map<Core::InterruptType, Address> interrupt_handlers_;
        bool interrupts_enabled_ = true;
        
        // Execution control
        ExecutionMode execution_mode_ = ExecutionMode::INTERPRETER;
        std::string cpu_name_;
        
        // Virtual methods for CPU-specific implementation
        virtual void ExecuteInstruction() = 0;
        virtual u32 FetchInstruction() = 0;
        virtual CycleCount GetInstructionCycles(u32 instruction) const = 0;
        virtual std::string DisassembleInstruction(u32 instruction, Address address) const = 0;
        virtual void HandleInterrupt(Core::InterruptType type) = 0;
        
        // Helper methods
        void UpdatePerformanceCounters(u32 instruction, CycleCount cycles);
        void CheckBreakpoints();
        void RecordTrace(u32 instruction);
        void HandleJITCompilation();
        CycleCount CalculateInstructionTiming(u32 instruction) const;
        
        // Memory access with timing simulation
        template<typename T>
        T ReadMemoryTimed(Address address);
        
        template<typename T>
        void WriteMemoryTimed(Address address, T value);
        
    private:
        // Pipeline simulation
        struct PipelineStage {
            u32 instruction = 0;
            Address address = 0;
            CycleCount remaining_cycles = 0;
            bool valid = false;
        };
        
        std::vector<PipelineStage> pipeline_;
        
        void InitializePipeline();
        void AdvancePipeline();
        bool HasPipelineHazard(u32 instruction) const;
    };

    // Template implementation details
    template<typename RegisterType, u32 RegisterCount, typename AddressType>
    ModernCPU<RegisterType, RegisterCount, AddressType>::ModernCPU(
        const std::string& name, Memory::IMemory* memory)
        : memory_(memory), cpu_name_(name) {
        
        registers_.fill(0);
        InitializePipeline();
        execution_start_ = std::chrono::high_resolution_clock::now();
        
        // Initialize JIT compiler if supported
        if (JIT::JITFactory::SupportsJIT()) {
            jit_compiler_ = JIT::JITFactory::CreateRecompiler(memory);
        }
    }

    // Additional specialized CPU implementations
    class MOS6502 : public ModernCPU<u8, 3, u16> {
    public:
        // 6502 registers: A, X, Y
        enum Registers { A = 0, X = 1, Y = 2 };
        enum Flags { CARRY = 0, ZERO = 1, INTERRUPT = 2, DECIMAL = 3, 
                    BREAK = 4, UNUSED = 5, OVERFLOW = 6, NEGATIVE = 7 };
        
        MOS6502(Memory::IMemory* memory);
        
    protected:
        void ExecuteInstruction() override;
        u32 FetchInstruction() override;
        CycleCount GetInstructionCycles(u32 instruction) const override;
        std::string DisassembleInstruction(u32 instruction, Address address) const override;
        void HandleInterrupt(Core::InterruptType type) override;
        
    private:
        u8 stack_pointer_ = 0xFF;
        
        // 6502-specific instruction implementations
        void ADC(u8 value);
        void SBC(u8 value);
        void AND(u8 value);
        void ORA(u8 value);
        void EOR(u8 value);
        void CMP(u8 value);
        void BIT(u8 value);
        
        // Addressing modes
        u16 AddressingMode_Immediate();
        u16 AddressingMode_ZeroPage();
        u16 AddressingMode_ZeroPageX();
        u16 AddressingMode_Absolute();
        u16 AddressingMode_AbsoluteX(bool& page_crossed);
        u16 AddressingMode_AbsoluteY(bool& page_crossed);
        u16 AddressingMode_IndirectX();
        u16 AddressingMode_IndirectY(bool& page_crossed);
    };

    class SharpLR35902 : public ModernCPU<u16, 4, u16> {
    public:
        // Game Boy CPU registers: AF, BC, DE, HL
        enum Registers { AF = 0, BC = 1, DE = 2, HL = 3 };
        enum Flags { ZERO = 7, SUBTRACT = 6, HALF_CARRY = 5, CARRY = 4 };
        
        SharpLR35902(Memory::IMemory* memory);
        
    protected:
        void ExecuteInstruction() override;
        u32 FetchInstruction() override;
        CycleCount GetInstructionCycles(u32 instruction) const override;
        std::string DisassembleInstruction(u32 instruction, Address address) const override;
        void HandleInterrupt(Core::InterruptType type) override;
        
    private:
        u16 stack_pointer_ = 0xFFFE;
        bool halted_ = false;
        bool stopped_ = false;
        
        // Game Boy specific features
        void HandleSTOP();
        void HandleHALT();
        void CB_PrefixedInstruction(u8 opcode);
    };
}
