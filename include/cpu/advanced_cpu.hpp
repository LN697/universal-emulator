#pragma once

#include "cpu/cpu_core.hpp"
#include "jit/jit_compiler.hpp"
#include "memory/advanced_memory.hpp"
#include <unordered_map>
#include <vector>
#include <memory>
#include <chrono>
#include <functional>
#include <fstream>
#include <bitset>
#include <queue>

namespace Emulator::CPU {
    using namespace Core;
    using namespace JIT;

    /**
     * @brief Advanced CPU features and debugging support
     */
    class CPUDebugger {
    public:
        enum class BreakpointType {
            EXECUTION,     // Break on instruction execution
            MEMORY_READ,   // Break on memory read
            MEMORY_WRITE,  // Break on memory write
            MEMORY_ACCESS, // Break on any memory access
            REGISTER,      // Break on register change
            CONDITIONAL    // Break on condition
        };
        
        struct Breakpoint {
            u32 id;
            BreakpointType type;
            Address address;
            u32 register_id;
            std::function<bool()> condition;
            bool enabled;
            u32 hit_count;
            u32 ignore_count;
            std::string description;
        };
        
        struct WatchPoint {
            u32 id;
            Address start_address;
            Address end_address;
            MemoryAccessType access_type;
            std::function<void(Address, u32, MemoryAccessType)> callback;
            bool enabled;
            u32 hit_count;
        };
        
        u32 AddBreakpoint(BreakpointType type, Address address, 
                         const std::string& description = "") {
            Breakpoint bp;
            bp.id = next_breakpoint_id_++;
            bp.type = type;
            bp.address = address;
            bp.enabled = true;
            bp.hit_count = 0;
            bp.ignore_count = 0;
            bp.description = description;
            
            breakpoints_[bp.id] = bp;
            return bp.id;
        }
        
        u32 AddConditionalBreakpoint(std::function<bool()> condition,
                                    const std::string& description = "") {
            Breakpoint bp;
            bp.id = next_breakpoint_id_++;
            bp.type = BreakpointType::CONDITIONAL;
            bp.condition = condition;
            bp.enabled = true;
            bp.hit_count = 0;
            bp.ignore_count = 0;
            bp.description = description;
            
            breakpoints_[bp.id] = bp;
            return bp.id;
        }
        
        u32 AddWatchPoint(Address start, Address end, MemoryAccessType type,
                         std::function<void(Address, u32, MemoryAccessType)> callback = nullptr) {
            WatchPoint wp;
            wp.id = next_watchpoint_id_++;
            wp.start_address = start;
            wp.end_address = end;
            wp.access_type = type;
            wp.callback = callback;
            wp.enabled = true;
            wp.hit_count = 0;
            
            watchpoints_[wp.id] = wp;
            return wp.id;
        }
        
        void RemoveBreakpoint(u32 id) {
            breakpoints_.erase(id);
        }
        
        void RemoveWatchPoint(u32 id) {
            watchpoints_.erase(id);
        }
        
        void EnableBreakpoint(u32 id, bool enabled) {
            auto it = breakpoints_.find(id);
            if (it != breakpoints_.end()) {
                it->second.enabled = enabled;
            }
        }
        
        void SetIgnoreCount(u32 id, u32 count) {
            auto it = breakpoints_.find(id);
            if (it != breakpoints_.end()) {
                it->second.ignore_count = count;
            }
        }
        
        bool ShouldBreak(BreakpointType type, Address address, u32 register_id = 0) {
            for (auto& [id, bp] : breakpoints_) {
                if (!bp.enabled || bp.type != type) continue;
                
                bool should_break = false;
                
                switch (type) {
                    case BreakpointType::EXECUTION:
                        should_break = (bp.address == address);
                        break;
                    case BreakpointType::REGISTER:
                        should_break = (bp.register_id == register_id);
                        break;
                    case BreakpointType::CONDITIONAL:
                        should_break = bp.condition && bp.condition();
                        break;
                    default:
                        should_break = (bp.address == address);
                        break;
                }
                
                if (should_break) {
                    bp.hit_count++;
                    
                    if (bp.ignore_count > 0) {
                        bp.ignore_count--;
                        continue;
                    }
                    
                    return true;
                }
            }
            
            return false;
        }
        
        bool ShouldWatchMemory(Address address, MemoryAccessType type) {
            for (auto& [id, wp] : watchpoints_) {
                if (!wp.enabled) continue;
                
                if (address >= wp.start_address && address <= wp.end_address &&
                    (static_cast<u8>(wp.access_type) & static_cast<u8>(type)) != 0) {
                    
                    wp.hit_count++;
                    
                    if (wp.callback) {
                        wp.callback(address, 0, type);
                    }
                    
                    return true;
                }
            }
            
            return false;
        }
        
        std::vector<Breakpoint> GetBreakpoints() const {
            std::vector<Breakpoint> result;
            for (const auto& [id, bp] : breakpoints_) {
                result.push_back(bp);
            }
            return result;
        }
        
        std::vector<WatchPoint> GetWatchPoints() const {
            std::vector<WatchPoint> result;
            for (const auto& [id, wp] : watchpoints_) {
                result.push_back(wp);
            }
            return result;
        }
        
    private:
        std::unordered_map<u32, Breakpoint> breakpoints_;
        std::unordered_map<u32, WatchPoint> watchpoints_;
        u32 next_breakpoint_id_ = 1;
        u32 next_watchpoint_id_ = 1;
    };

    /**
     * @brief Advanced CPU tracer for instruction-level debugging
     */
    class CPUTracer {
    public:
        struct TraceEntry {
            u64 cycle_count;
            Address pc;
            u32 instruction;
            std::string disassembly;
            std::vector<u32> register_values;
            std::vector<std::pair<Address, u32>> memory_reads;
            std::vector<std::pair<Address, u32>> memory_writes;
            u32 execution_time_ns;
        };
        
        void EnableTracing(bool enable) {
            tracing_enabled_ = enable;
        }
        
        void SetTraceBufferSize(u32 size) {
            max_trace_entries_ = size;
            while (trace_buffer_.size() > size) {
                trace_buffer_.pop_front();
            }
        }
        
        void AddTraceEntry(const TraceEntry& entry) {
            if (!tracing_enabled_) return;
            
            trace_buffer_.push_back(entry);
            
            if (trace_buffer_.size() > max_trace_entries_) {
                trace_buffer_.pop_front();
            }
        }
        
        void RecordInstruction(Address pc, u32 instruction, const std::string& disasm,
                             const std::vector<u32>& registers, u64 cycle_count) {
            if (!tracing_enabled_) return;
            
            TraceEntry entry;
            entry.cycle_count = cycle_count;
            entry.pc = pc;
            entry.instruction = instruction;
            entry.disassembly = disasm;
            entry.register_values = registers;
            entry.execution_time_ns = 0; // Would measure actual execution time
            
            AddTraceEntry(entry);
        }
        
        void RecordMemoryRead(Address address, u32 value) {
            if (!trace_buffer_.empty()) {
                trace_buffer_.back().memory_reads.emplace_back(address, value);
            }
        }
        
        void RecordMemoryWrite(Address address, u32 value) {
            if (!trace_buffer_.empty()) {
                trace_buffer_.back().memory_writes.emplace_back(address, value);
            }
        }
        
        const std::deque<TraceEntry>& GetTraceBuffer() const {
            return trace_buffer_;
        }
        
        void ClearTrace() {
            trace_buffer_.clear();
        }
        
        bool SaveTrace(const std::string& filename) const {
            std::ofstream file(filename);
            if (!file.is_open()) return false;
            
            file << "Cycle,PC,Instruction,Disassembly,Registers,MemReads,MemWrites\n";
            
            for (const auto& entry : trace_buffer_) {
                file << entry.cycle_count << ","
                     << "0x" << std::hex << entry.pc << ","
                     << "0x" << std::hex << entry.instruction << ","
                     << entry.disassembly << ",";
                
                // Write register values
                for (size_t i = 0; i < entry.register_values.size(); ++i) {
                    if (i > 0) file << ";";
                    file << "R" << i << "=0x" << std::hex << entry.register_values[i];
                }
                file << ",";
                
                // Write memory reads
                for (size_t i = 0; i < entry.memory_reads.size(); ++i) {
                    if (i > 0) file << ";";
                    file << "0x" << std::hex << entry.memory_reads[i].first 
                         << "=0x" << std::hex << entry.memory_reads[i].second;
                }
                file << ",";
                
                // Write memory writes
                for (size_t i = 0; i < entry.memory_writes.size(); ++i) {
                    if (i > 0) file << ";";
                    file << "0x" << std::hex << entry.memory_writes[i].first 
                         << "=0x" << std::hex << entry.memory_writes[i].second;
                }
                file << "\n";
            }
            
            return true;
        }
        
    private:
        bool tracing_enabled_ = false;
        u32 max_trace_entries_ = 10000;
        std::deque<TraceEntry> trace_buffer_;
    };

    /**
     * @brief Performance monitoring and analysis
     */
    class CPUPerformanceMonitor {
    public:
        struct PerformanceCounters {
            u64 total_instructions = 0;
            u64 total_cycles = 0;
            u64 branch_instructions = 0;
            u64 branch_mispredictions = 0;
            u64 cache_hits = 0;
            u64 cache_misses = 0;
            u64 pipeline_stalls = 0;
            u64 memory_accesses = 0;
            u64 jit_compilations = 0;
            u64 jit_executions = 0;
            
            f64 GetIPC() const {
                return total_cycles > 0 ? static_cast<f64>(total_instructions) / static_cast<f64>(total_cycles) : 0.0;
            }
            
            f64 GetBranchPredictionAccuracy() const {
                return branch_instructions > 0 ? 
                    1.0 - (static_cast<f64>(branch_mispredictions) / static_cast<f64>(branch_instructions)) : 1.0;
            }
            
            f64 GetCacheHitRatio() const {
                u64 total = cache_hits + cache_misses;
                return total > 0 ? static_cast<f64>(cache_hits) / static_cast<f64>(total) : 1.0;
            }
            
            f64 GetJITSpeedup() const {
                return jit_executions > 0 ? 
                    static_cast<f64>(jit_executions) / static_cast<f64>(jit_executions + total_instructions) : 0.0;
            }
        };
        
        void IncrementCounter(const std::string& counter_name, u64 value = 1) {
            counters_[counter_name] += value;
        }
        
        u64 GetCounter(const std::string& counter_name) const {
            auto it = counters_.find(counter_name);
            return it != counters_.end() ? it->second : 0;
        }
        
        void ResetCounters() {
            counters_.clear();
            performance_counters_ = PerformanceCounters{};
        }
        
        PerformanceCounters GetPerformanceCounters() const {
            return performance_counters_;
        }
        
        void UpdatePerformanceCounters(const PerformanceCounters& counters) {
            performance_counters_ = counters;
        }
        
        void StartProfiling() {
            profiling_start_time_ = std::chrono::high_resolution_clock::now();
            profiling_enabled_ = true;
        }
        
        void StopProfiling() {
            profiling_enabled_ = false;
            profiling_end_time_ = std::chrono::high_resolution_clock::now();
        }
        
        f64 GetProfilingDuration() const {
            auto duration = profiling_end_time_ - profiling_start_time_;
            return std::chrono::duration<f64>(duration).count();
        }
        
    private:
        std::unordered_map<std::string, u64> counters_;
        PerformanceCounters performance_counters_;
        bool profiling_enabled_ = false;
        std::chrono::high_resolution_clock::time_point profiling_start_time_;
        std::chrono::high_resolution_clock::time_point profiling_end_time_;
    };

    /**
     * @brief Advanced CPU implementation with JIT, profiling, and debugging
     */
    template<typename RegisterType, size_t RegisterCount, typename FlagType>
    class AdvancedCPU : public GenericCPU<RegisterType, RegisterCount, FlagType> {
    public:
        using BaseClass = GenericCPU<RegisterType, RegisterCount, FlagType>;
        using RegisterFileType = typename BaseClass::RegisterFileType;
        using FlagsType = typename BaseClass::FlagsType;
        
        explicit AdvancedCPU(const std::string& name, Memory::IMemory* memory,
                           std::unique_ptr<IInstructionDecoder> decoder)
            : BaseClass(name, memory, std::move(decoder))
            , profiler_(std::make_unique<JIT::BasicExecutionProfiler>())
            , performance_monitor_(std::make_unique<CPUPerformanceMonitor>())
            , debugger_(std::make_unique<CPUDebugger>())
            , tracer_(std::make_unique<CPUTracer>()) {
            
            // Initialize JIT compiler
            InitializeJIT();
            
            // Set default execution mode
            this->execution_mode_ = ExecutionMode::INTERPRETED;
        }
        
        // Enhanced execution with JIT compilation
        void ExecuteInstruction() override {
            auto start_time = std::chrono::high_resolution_clock::now();
            
            // Check breakpoints
            if (debugger_->ShouldBreak(CPUDebugger::BreakpointType::EXECUTION, this->pc_)) {
                TriggerBreakpoint();
                return;
            }
            
            // Profiling and statistics
            profiler_->RecordExecution(this->pc_, 1);
            performance_monitor_->IncrementCounter("total_instructions");
            
            // Choose execution path based on mode
            switch (this->execution_mode_) {
                case ExecutionMode::JIT_COMPILED:
                    ExecuteWithJIT();
                    break;
                case ExecutionMode::CACHED_INTERPRETED:
                    ExecuteWithCache();
                    break;
                case ExecutionMode::INTERPRETED:
                default:
                    ExecuteInterpreted();
                    break;
            }
            
            auto end_time = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::nanoseconds>(end_time - start_time);
            
            // Update performance metrics
            performance_monitor_->IncrementCounter("total_cycles", 1);
            
            // Record in trace if enabled
            if (tracer_enabled_) {
                RecordTrace(static_cast<Core::u32>(duration.count()));
            }
        }
        
        // JIT compilation control
        void EnableJIT(bool enable) {
            jit_enabled_ = enable;
            if (enable) {
                this->execution_mode_ = ExecutionMode::JIT_COMPILED;
            } else {
                this->execution_mode_ = ExecutionMode::INTERPRETED;
            }
        }
        
        void SetJITThreshold(u32 threshold) {
            jit_threshold_ = threshold;
        }
        
        void InvalidateJITCache(Address start, Address end) {
            if (jit_compiler_) {
                jit_compiler_->InvalidateRegion(start, end);
            }
        }
        
        // Debugging interface
        CPUDebugger& GetDebugger() { return *debugger_; }
        CPUTracer& GetTracer() { return *tracer_; }
        CPUPerformanceMonitor& GetPerformanceMonitor() { return *performance_monitor_; }
        JIT::BasicExecutionProfiler& GetProfiler() { return *profiler_; }
        
        void EnableTracing(bool enable) {
            tracer_enabled_ = enable;
            tracer_->EnableTracing(enable);
        }
        
        void EnableProfiling(bool enable) {
            profiling_enabled_ = enable;
            if (enable) {
                performance_monitor_->StartProfiling();
                // profiler_->StartRealTimeMonitoring(); // Not available in basic ExecutionProfiler
            } else {
                performance_monitor_->StopProfiling();
                // profiler_->StopRealTimeMonitoring(); // Not available in basic ExecutionProfiler
            }
        }
        
        // Advanced disassembly with annotations
        std::string DisassembleAdvanced(Address address, u32 count = 1) const {
            std::ostringstream oss;
            
            for (u32 i = 0; i < count; ++i) {
                Address current_addr = address + i * 4; // Assume 4-byte instructions
                
                // Get basic disassembly
                auto disasm = this->Disassemble(current_addr, 1);
                
                // Add profiling information
                auto profile = profiler_->GetProfile(current_addr);
                
                oss << std::hex << std::setw(8) << std::setfill('0') << current_addr << ": ";
                oss << disasm;
                
                // Add execution count annotation
                if (profile.execution_count > 0) {
                    oss << " ; executed " << profile.execution_count << " times";
                    if (profile.is_hot_spot) {
                        oss << " [HOT]";
                    }
                }
                
                // Add branch prediction info
                if (!profile.branch_targets.empty()) {
                    auto& branch_address = profile.branch_targets[0];
                    auto it = profile.branch_counts.find(branch_address);
                    if (it != profile.branch_counts.end()) {
                        oss << " ; branch to " << std::hex << branch_address 
                            << " taken " << it->second << " times";
                    }
                }
                
                oss << "\n";
            }
            
            return oss.str();
        }
        
        // Time travel debugging support
        void CreateCheckpoint() {
            this->SaveState(checkpoint_data_);
            checkpoint_cycle_ = this->total_cycles_;
        }
        
        void RestoreCheckpoint() {
            if (!checkpoint_data_.empty()) {
                this->LoadState(checkpoint_data_);
                this->total_cycles_ = checkpoint_cycle_;
            }
        }
        
        // CPU state inspection for debugging
        std::string GetDetailedState() const {
            std::ostringstream oss;
            
            oss << "CPU State:\n";
            oss << "  PC: 0x" << std::hex << this->pc_ << "\n";
            oss << "  SP: 0x" << std::hex << this->stack_pointer_ << "\n";
            oss << "  Flags: 0x" << std::hex << this->flags_.GetValue() << "\n";
            
            // Register dump
            oss << "  Registers:\n";
            for (size_t i = 0; i < RegisterCount; ++i) {
                oss << "    R" << i << ": 0x" << std::hex 
                    << this->registers_[i] << "\n";
            }
            
            // Performance statistics
            auto perf = performance_monitor_->GetPerformanceCounters();
            oss << "  Performance:\n";
            oss << "    Instructions: " << perf.total_instructions << "\n";
            oss << "    Cycles: " << perf.total_cycles << "\n";
            oss << "    IPC: " << std::fixed << std::setprecision(2) << perf.GetIPC() << "\n";
            oss << "    Cache Hit Ratio: " << std::fixed << std::setprecision(1) 
                << (perf.GetCacheHitRatio() * 100.0) << "%\n";
            
            return oss.str();
        }
        
    protected:
        // JIT compilation system
        std::unique_ptr<GenericDynamicRecompiler> jit_compiler_;
        std::unique_ptr<JIT::BasicExecutionProfiler> profiler_;
        std::unique_ptr<CPUPerformanceMonitor> performance_monitor_;
        std::unique_ptr<CPUDebugger> debugger_;
        std::unique_ptr<CPUTracer> tracer_;
        
        bool jit_enabled_ = false;
        u32 jit_threshold_ = 100;
        bool profiling_enabled_ = false;
        bool tracer_enabled_ = false;
        
        // Checkpointing for time-travel debugging
        std::vector<u8> checkpoint_data_;
        u64 checkpoint_cycle_ = 0;
        
        void InitializeJIT() {
            // Initialize JIT compiler with appropriate backend
            // This would be platform-specific
        }
        
        void ExecuteWithJIT() {
            // Check if current address is compiled
            if (jit_compiler_ && jit_compiler_->IsCompiled(this->pc_)) {
                // Execute compiled code
                ExecuteCompiledCode();
                performance_monitor_->IncrementCounter("jit_executions");
            } else {
                // Check if should compile
                auto profile = profiler_->GetProfile(this->pc_);
                if (profile.execution_count >= jit_threshold_) {
                    CompileCurrentBlock();
                    performance_monitor_->IncrementCounter("jit_compilations");
                }
                
                // Fall back to interpretation
                ExecuteInterpreted();
            }
        }
        
        void ExecuteWithCache() {
            // Use cached decoded instructions
            auto decoded = this->FetchAndDecode();
            decoded.handler();
            this->pc_ += decoded.length;
            this->total_cycles_ += decoded.cycles;
        }
        
        void ExecuteInterpreted() {
            // Standard interpretation
            BaseClass::ExecuteInstruction();
        }
        
        void ExecuteCompiledCode() {
            // Execute JIT-compiled native code
            // Implementation would depend on the JIT backend
        }
        
        void CompileCurrentBlock() {
            if (!jit_compiler_) return;
            
            // Compile current basic block
            void* compiled_code = jit_compiler_->CompileFunction(this->pc_, 32);
            if (compiled_code) {
                // Code successfully compiled
            }
        }
        
        void TriggerBreakpoint() {
            // Pause execution and notify debugger
            this->halted_ = true;
            // Would trigger debugger interface in a real implementation
        }
        
        void RecordTrace(u32 execution_time_ns) {
            auto decoded = this->FetchAndDecode();
            
            CPUTracer::TraceEntry entry;
            entry.cycle_count = this->total_cycles_;
            entry.pc = this->pc_;
            entry.instruction = decoded.opcode;
            entry.disassembly = decoded.mnemonic;
            entry.execution_time_ns = execution_time_ns;
            
            // Record register values
            for (size_t i = 0; i < RegisterCount; ++i) {
                entry.register_values.push_back(this->registers_[i]);
            }
            
            tracer_->AddTraceEntry(entry);
        }
    };

} // namespace Emulator::CPU
