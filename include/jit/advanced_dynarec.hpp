#pragma once

#include "core/types.hpp"
#include "memory/memory.hpp"
#include <vector>
#include <unordered_map>
#include <memory>
#include <functional>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <queue>
#include <bitset>
#include <chrono>

namespace Emulator::JIT {
    // Import Core types for convenience
    using namespace Core;
    
    /**
     * @brief Advanced JIT compilation modes
     */
    enum class CompilationMode : u8 {
        INTERPRETER,           // Pure interpretation for debugging
        CACHED_INTERPRETER,    // Interpretation with instruction caching
        BASIC_JIT,            // Simple JIT compilation
        OPTIMIZING_JIT,       // Advanced optimizations enabled
        ADAPTIVE_JIT,         // Runtime profiling and recompilation
        SPECULATIVE_JIT       // Speculative optimization with guards
    };

    /**
     * @brief Intermediate Representation instruction types
     */
    enum class IROpcode : u16 {
        // Basic operations
        NOP, HALT, BREAKPOINT,
        
        // Memory operations
        LOAD8, LOAD16, LOAD32,
        STORE8, STORE16, STORE32,
        LOAD_IMM8, LOAD_IMM16, LOAD_IMM32,
        
        // Arithmetic operations
        ADD, SUB, MUL, DIV, MOD,
        ADD_IMM, SUB_IMM, MUL_IMM,
        INC, DEC, NEG, ABS,
        
        // Bitwise operations
        AND, OR, XOR, NOT,
        SHL, SHR, SAR, ROL, ROR,
        AND_IMM, OR_IMM, XOR_IMM,
        
        // Comparison operations
        CMP, TEST, CMP_IMM,
        SET_EQ, SET_NE, SET_LT, SET_LE, SET_GT, SET_GE,
        SET_ULT, SET_ULE, SET_UGT, SET_UGE,
        
        // Control flow
        JUMP, JUMP_COND, CALL, RETURN,
        JUMP_INDIRECT, CALL_INDIRECT,
        
        // Register operations
        MOV, PUSH, POP, SWAP,
        PUSH_ALL, POP_ALL,
        
        // Special operations
        SYSCALL, INTERRUPT, ATOMIC_EXCHANGE,
        MEMORY_BARRIER, CACHE_FLUSH,
        
        // Vectorized operations (for parallel processing)
        VEC_ADD, VEC_MUL, VEC_DOT, VEC_CROSS,
        
        // Profiling and debugging
        PROFILE_START, PROFILE_END,
        TRACE_ENTER, TRACE_EXIT,
        
        // Optimization hints
        LIKELY_BRANCH, UNLIKELY_BRANCH,
        PREFETCH, ASSUME_ALIGNED,
        
        // Custom instructions for specific systems
        CUSTOM_BASE = 0x8000
    };

    /**
     * @brief Enhanced IR instruction with optimization metadata
     */
    struct IRInstruction {
        IROpcode opcode;
        
        // Operands
        u32 dest_reg = INVALID_REG;
        u32 src_reg1 = INVALID_REG;
        u32 src_reg2 = INVALID_REG;
        u64 immediate = 0;
        Address address = 0;
        
        // Type information
        u8 data_size = 1; // 1, 2, 4, 8 bytes
        bool is_signed = false;
        bool has_immediate = false;
        bool is_conditional = false;
        
        // Optimization metadata
        bool is_hot = false;
        bool is_loop_invariant = false;
        bool is_pure = false; // No side effects
        bool is_commutative = false;
        u32 execution_count = 0;
        f64 branch_probability = 0.5;
        
        // Data flow analysis
        std::bitset<32> uses_registers;
        std::bitset<32> defines_registers;
        std::vector<u32> memory_dependencies;
        
        // Source location for debugging
        Address guest_address = 0;
        u32 guest_instruction = 0;
        
        static constexpr u32 INVALID_REG = 0xFFFFFFFF;
        
        bool IsMemoryOperation() const {
            return opcode >= IROpcode::LOAD8 && opcode <= IROpcode::STORE32;
        }
        
        bool IsControlFlow() const {
            return opcode >= IROpcode::JUMP && opcode <= IROpcode::CALL_INDIRECT;
        }
        
        bool IsArithmetic() const {
            return opcode >= IROpcode::ADD && opcode <= IROpcode::ABS;
        }
        
        bool ModifiesFlags() const {
            return IsArithmetic() || opcode == IROpcode::CMP || opcode == IROpcode::TEST;
        }
    };

    /**
     * @brief Compilation unit representing a basic block or function
     */
    class CompilationUnit {
    public:
        Address start_address;
        Address end_address;
        std::vector<IRInstruction> instructions;
        std::vector<Address> branch_targets;
        std::vector<Address> call_targets;
        
        // Execution statistics
        u64 execution_count = 0;
        u64 total_cycles = 0;
        f64 average_cycles_per_execution = 0.0;
        
        // Optimization state
        bool is_optimized = false;
        u32 optimization_level = 0;
        std::chrono::milliseconds compilation_time{0};
        
        // Generated native code
        void* native_code = nullptr;
        u32 native_code_size = 0;
        
        // Control flow graph
        struct BasicBlock {
            u32 start_instruction;
            u32 end_instruction;
            std::vector<u32> predecessors;
            std::vector<u32> successors;
            bool is_loop_header = false;
            u32 loop_depth = 0;
        };
        
        std::vector<BasicBlock> basic_blocks;
        
        ~CompilationUnit() {
            if (native_code) {
                FreeExecutableMemory(native_code, native_code_size);
            }
        }
        
        void BuildControlFlowGraph();
        void AnalyzeLoops();
        f64 GetSpeedup() const;
        
    private:
        void* FreeExecutableMemory(void* memory, u32 size);
    };

    /**
     * @brief Advanced profiler for runtime optimization decisions
     */
    class ExecutionProfiler {
    public:
        ExecutionProfiler();
        ~ExecutionProfiler();
        
        struct ProfileData {
            u64 execution_count = 0;
            u64 total_cycles = 0;
            f64 average_cycles = 0.0;
            bool is_hot_spot = false;
            
            // Timing information
            std::chrono::high_resolution_clock::time_point last_execution;
            f64 hotness_score = 0.0;
            
            // Branch prediction data
            std::unordered_map<Address, u64> branch_taken_count;
            std::unordered_map<Address, u64> branch_not_taken_count;
            
            // Memory access patterns
            std::unordered_map<Address, u64> memory_read_count;
            std::unordered_map<Address, u64> memory_write_count;
            
            // Call frequency
            std::unordered_map<Address, u64> call_frequency;
            
            // Loop characteristics
            u32 average_loop_iterations = 0;
            u32 max_loop_iterations = 0;
        };
        
        void RecordExecution(Address address, CycleCount cycles);
        void RecordBranch(Address address, bool taken);
        void RecordMemoryAccess(Address address, bool is_write);
        void RecordFunctionCall(Address from, Address to);
        void RecordLoop(Address loop_header, u32 iterations);
        
        ProfileData GetProfileData(Address address) const;
        ProfileData GetProfile(Address address) const;  // Alias for compatibility
        std::vector<Address> GetHotSpots(u32 threshold = 1000) const;
        f64 GetBranchPredictionAccuracy(Address address) const;
        u32 GetProfileCount() const;
        
        void Reset();
        void SaveProfile(const std::string& filename) const;
        void LoadProfile(const std::string& filename);
        
    private:
        std::unordered_map<Address, ProfileData> profiles_;
        u64 total_executions_ = 0;
        u32 hot_spot_threshold_ = 1000;
        mutable std::shared_mutex mutex_;
    };

    /**
     * @brief Advanced optimization passes
     */
    class OptimizationPipeline {
    public:
        enum class OptimizationPass : u32 {
            CONSTANT_FOLDING = 1 << 0,
            DEAD_CODE_ELIMINATION = 1 << 1,
            COMMON_SUBEXPRESSION_ELIMINATION = 1 << 2,
            LOOP_INVARIANT_CODE_MOTION = 1 << 3,
            LOOP_UNROLLING = 1 << 4,
            INLINING = 1 << 5,
            VECTORIZATION = 1 << 6,
            REGISTER_ALLOCATION = 1 << 7,
            PEEPHOLE_OPTIMIZATION = 1 << 8,
            BRANCH_OPTIMIZATION = 1 << 9,
            MEMORY_ACCESS_OPTIMIZATION = 1 << 10,
            SPECULATIVE_OPTIMIZATION = 1 << 11,
            PROFILE_GUIDED_OPTIMIZATION = 1 << 12,
            ALL = 0xFFFFFFFF
        };
        
        void SetEnabledPasses(u32 passes);
        void SetOptimizationLevel(u32 level); // 0-3
        
        std::vector<IRInstruction> Optimize(const std::vector<IRInstruction>& instructions,
                                          const ExecutionProfiler::ProfileData& profile_data);
        
        // Individual optimization passes
        std::vector<IRInstruction> ConstantFolding(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> DeadCodeElimination(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> CommonSubexpressionElimination(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> LoopInvariantCodeMotion(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> LoopUnrolling(const std::vector<IRInstruction>& ir, u32 max_unroll = 4);
        std::vector<IRInstruction> Vectorization(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> RegisterAllocation(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> PeepholeOptimization(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> BranchOptimization(const std::vector<IRInstruction>& ir,
                                                     const ExecutionProfiler::ProfileData& profile);
        
        struct OptimizationStatistics {
            u32 instructions_before = 0;
            u32 instructions_after = 0;
            u32 constant_folds = 0;
            u32 dead_instructions_removed = 0;
            u32 common_subexpressions_eliminated = 0;
            u32 loops_unrolled = 0;
            u32 functions_inlined = 0;
            u32 vectorized_operations = 0;
            std::chrono::milliseconds optimization_time{0};
        };
        
        OptimizationStatistics GetLastOptimizationStats() const { return last_stats_; }
        
    private:
        u32 enabled_passes_ = static_cast<u32>(OptimizationPass::ALL);
        u32 optimization_level_ = 2;
        OptimizationStatistics last_stats_;
        
        // Data flow analysis
        struct DefUseChain {
            std::unordered_map<u32, std::vector<u32>> definitions; // reg -> instruction indices
            std::unordered_map<u32, std::vector<u32>> uses;        // reg -> instruction indices
        };
        
        DefUseChain AnalyzeDataFlow(const std::vector<IRInstruction>& ir);
        std::vector<u32> FindDominators(const std::vector<IRInstruction>& ir);
        bool IsLoopInvariant(const IRInstruction& instr, const std::vector<u32>& loop_instructions);
    };

    /**
     * @brief Platform-specific native code generator interface
     */
    class INativeCodeGenerator {
    public:
        struct CompilationResult {
            void* code = nullptr;
            u32 size = 0;
            bool success = false;
            std::string error_message;
            std::vector<Address> relocation_addresses;
            std::chrono::milliseconds compilation_time{0};
        };
        
        virtual ~INativeCodeGenerator() = default;
        
        virtual CompilationResult Compile(const std::vector<IRInstruction>& ir,
                                        const ExecutionProfiler::ProfileData* profile = nullptr) = 0;
        virtual bool IsSupported() const = 0;
        virtual std::string GetArchitecture() const = 0;
        virtual u32 GetOptimizationLevel() const = 0;
        virtual void SetOptimizationLevel(u32 level) = 0;
        
        // Platform-specific features
        virtual bool SupportsVectorization() const = 0;
        virtual bool SupportsBranchPrediction() const = 0;
        virtual u32 GetRegisterCount() const = 0;
        virtual u32 GetCacheLineSize() const = 0;
        
        // Memory management
        virtual void* AllocateExecutableMemory(u32 size) = 0;
        virtual void FreeExecutableMemory(void* memory, u32 size) = 0;
        virtual bool MakeMemoryExecutable(void* memory, u32 size) = 0;
    };

    /**
     * @brief x86-64 native code generator with AVX2 support
     */
    class X64CodeGenerator : public INativeCodeGenerator {
    public:
        X64CodeGenerator();
        ~X64CodeGenerator() override = default;
        
        CompilationResult Compile(const std::vector<IRInstruction>& ir,
                                const ExecutionProfiler::ProfileData* profile = nullptr) override;
        bool IsSupported() const override;
        std::string GetArchitecture() const override { return "x86-64"; }
        u32 GetOptimizationLevel() const override { return optimization_level_; }
        void SetOptimizationLevel(u32 level) override { optimization_level_ = level; }
        
        bool SupportsVectorization() const override { return has_avx2_; }
        bool SupportsBranchPrediction() const override { return true; }
        u32 GetRegisterCount() const override { return 16; }
        u32 GetCacheLineSize() const override { return 64; }
        
        void* AllocateExecutableMemory(u32 size) override;
        void FreeExecutableMemory(void* memory, u32 size) override;
        bool MakeMemoryExecutable(void* memory, u32 size) override;
        
    private:
        class X64Assembler; // Forward declaration
        std::unique_ptr<X64Assembler> assembler_;
        
        u32 optimization_level_ = 2;
        bool has_sse41_ = false;
        bool has_avx2_ = false;
        bool has_bmi2_ = false;
        
        void DetectCPUFeatures();
        void EmitFunction(X64Assembler& assembler, const std::vector<IRInstruction>& ir);
        void EmitInstruction(X64Assembler& assembler, const IRInstruction& instr);
        void EmitPrologue(X64Assembler& assembler);
        void EmitEpilogue(X64Assembler& assembler);
    };

    /**
     * @brief Advanced dynamic recompiler with speculative optimization
     */
    class AdvancedDynamicRecompiler {
    public:
        AdvancedDynamicRecompiler(Memory::IMemory* memory, 
                                std::unique_ptr<INativeCodeGenerator> generator);
        ~AdvancedDynamicRecompiler();
        
        // Configuration
        void SetCompilationMode(CompilationMode mode);
        void SetCompilationThreshold(u32 threshold);
        void SetMaxCacheSize(u32 size_mb);
        void EnableSpeculativeOptimization(bool enable);
        void EnableBackgroundCompilation(bool enable);
        
        // Execution
        void Execute(Address start_address);
        void ExecuteFunction(Address function_address);
        bool StepInstruction(Address address);
        
        // Cache management
        void InvalidateCode(Address start, Address end);
        void FlushCodeCache();
        void PrecompileFunction(Address address);
        
        // Profiling and statistics
        struct CompilerStatistics {
            u64 total_compilations = 0;
            u64 speculative_compilations = 0;
            u64 deoptimizations = 0;
            u64 cache_hits = 0;
            u64 cache_misses = 0;
            f64 compilation_hit_ratio = 0.0;
            f64 average_speedup = 0.0;
            std::chrono::milliseconds total_compilation_time{0};
            u32 current_cache_usage_mb = 0;
        };
        
        CompilerStatistics GetStatistics() const;
        void ResetStatistics();
        
        // Debugging support
        void SetBreakpoint(Address address);
        void RemoveBreakpoint(Address address);
        void EnableSingleStep(bool enable);
        void DumpCompiledCode(Address address, const std::string& filename);
        
    private:
        struct CompiledFunction {
            Address guest_address;
            void* native_code;
            u32 native_size;
            u64 execution_count;
            bool is_speculative;
            std::vector<Address> guard_addresses;
            std::chrono::steady_clock::time_point compile_time;
        };
        
        Memory::IMemory* memory_;
        std::unique_ptr<INativeCodeGenerator> code_generator_;
        std::unique_ptr<ExecutionProfiler> profiler_;
        std::unique_ptr<OptimizationPipeline> optimizer_;
        
        CompilationMode compilation_mode_ = CompilationMode::ADAPTIVE_JIT;
        u32 compilation_threshold_ = 100;
        u32 max_cache_size_mb_ = 64;
        bool speculative_optimization_ = true;
        bool background_compilation_ = true;
        
        // Code cache
        std::unordered_map<Address, CompiledFunction> code_cache_;
        std::vector<Address> lru_list_;
        u32 current_cache_size_ = 0;
        mutable std::shared_mutex cache_mutex_;
        
        // Background compilation
        std::queue<Address> compilation_queue_;
        std::thread compilation_thread_;
        std::mutex queue_mutex_;
        std::condition_variable queue_condition_;
        std::atomic<bool> compilation_active_{true};
        
        // Statistics
        mutable CompilerStatistics stats_;
        
        // Helper methods
        CompiledFunction* FindCompiledFunction(Address address);
        void CompileFunction(Address address, bool speculative = false);
        void BackgroundCompilationWorker();
        void EvictLRUFunction();
        void DeoptimizeFunction(Address address);
        bool ValidateSpeculativeAssumptions(const CompiledFunction& function);
        
        // Guest code analysis
        std::vector<IRInstruction> AnalyzeAndTranslate(Address start_address, u32 max_instructions = 100);
        Address FindFunctionEnd(Address start_address);
        std::vector<Address> FindBranchTargets(Address start, Address end);
    };

    /**
     * @brief Factory for creating platform-specific components
     */
    class JITFactory {
    public:
        static std::unique_ptr<INativeCodeGenerator> CreateNativeCodeGenerator();
        static std::unique_ptr<ExecutionProfiler> CreateProfiler();
        static std::unique_ptr<OptimizationPipeline> CreateOptimizer();
        static std::unique_ptr<AdvancedDynamicRecompiler> CreateRecompiler(Memory::IMemory* memory);
        
        // Platform detection
        static std::string GetHostArchitecture();
        static bool SupportsJIT();
        static std::vector<std::string> GetSupportedFeatures();
    };
}
