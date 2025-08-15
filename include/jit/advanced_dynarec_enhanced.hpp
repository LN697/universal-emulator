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
#include <shared_mutex>
#include <condition_variable>
#include <chrono>
#include <queue>
#include <bitset>
#include <algorithm>
#include <immintrin.h>  // For SIMD operations

namespace Emulator::JIT {
    using namespace Core;

    /**
     * @brief Advanced JIT compilation modes with adaptive strategies
     */
    enum class CompilationMode : u8 {
        INTERPRETER,           // Pure interpretation for debugging/fallback
        CACHED_INTERPRETER,    // Interpretation with instruction caching and fast dispatch
        BASIC_JIT,            // Simple JIT compilation with minimal optimizations
        OPTIMIZING_JIT,       // Advanced optimizations: CSE, DCE, loop optimizations
        ADAPTIVE_JIT,         // Runtime profiling with automatic recompilation
        SPECULATIVE_JIT,      // Speculative optimization with deoptimization guards
        PARALLEL_JIT          // Multi-threaded compilation with background optimization
    };

    /**
     * @brief Enhanced IR instruction types with advanced SIMD and system-specific operations
     */
    enum class IROpcode : u16 {
        // Basic operations
        NOP = 0x0000, HALT, BREAKPOINT, FENCE, BARRIER,
        
        // Memory operations - Enhanced with prefetching and atomic operations
        LOAD8 = 0x0010, LOAD16, LOAD32, LOAD64,
        STORE8, STORE16, STORE32, STORE64,
        LOAD_IMM8, LOAD_IMM16, LOAD_IMM32, LOAD_IMM64,
        ATOMIC_LOAD, ATOMIC_STORE, ATOMIC_CAS, ATOMIC_ADD,
        PREFETCH_L1, PREFETCH_L2, PREFETCH_L3, PREFETCH_NTA,
        
        // Arithmetic operations - Extended with SIMD variants
        ADD = 0x0030, SUB, MUL, DIV, MOD, DIVMOD,
        ADD_IMM, SUB_IMM, MUL_IMM, DIV_IMM,
        INC, DEC, NEG, ABS, MIN, MAX,
        MADD, MSUB, FMA, FMS,           // Fused multiply-add operations
        SADD, SSUB, SMUL,               // Saturated arithmetic
        
        // SIMD arithmetic operations
        VEC_ADD = 0x0050, VEC_SUB, VEC_MUL, VEC_DIV,
        VEC_MIN, VEC_MAX, VEC_ABS, VEC_NEG,
        VEC_DOT, VEC_CROSS, VEC_MADD, VEC_HADD,
        VEC_PACK, VEC_UNPACK, VEC_SHUFFLE, VEC_BLEND,
        
        // Bitwise operations - Enhanced with population count and bit manipulation
        AND = 0x0070, OR, XOR, NOT, ANDN,
        SHL, SHR, SAR, ROL, ROR,
        AND_IMM, OR_IMM, XOR_IMM,
        CLZ, CTZ, POPCNT, PARITY,       // Count leading/trailing zeros, population count
        BSWAP, BITREVERSE, EXTRACT, INSERT, // Bit manipulation
        
        // Comparison operations - Extended with floating-point comparisons
        CMP = 0x0090, TEST, CMP_IMM, CMP_FP,
        SET_EQ, SET_NE, SET_LT, SET_LE, SET_GT, SET_GE,
        SET_ULT, SET_ULE, SET_UGT, SET_UGE,
        SET_FEQ, SET_FNE, SET_FLT, SET_FLE, SET_FGT, SET_FGE,
        SET_ORDERED, SET_UNORDERED,
        
        // Control flow - Enhanced with indirect jumps and call optimizations
        JUMP = 0x00B0, JUMP_COND, CALL, RETURN, TAIL_CALL,
        JUMP_INDIRECT, CALL_INDIRECT, RETURN_INDIRECT,
        SWITCH, JUMP_TABLE, COMPUTED_GOTO,
        
        // Register operations - Extended with register renaming hints
        MOV = 0x00D0, PUSH, POP, SWAP, XCHG,
        PUSH_ALL, POP_ALL, SPILL, RELOAD,
        MOVE_HINT, RENAME_HINT, BARRIER_REG,
        
        // Floating-point operations
        FADD = 0x00F0, FSUB, FMUL, FDIV, FMOD,
        FSQRT, FSIN, FCOS, FTAN, FATAN2,
        FABS, FNEG, FMIN, FMAX, FROUND,
        F2I, I2F, F2D, D2F,             // Type conversions
        
        // System and special operations
        SYSCALL = 0x0110, INTERRUPT, CPUID, RDTSC,
        MEMORY_BARRIER, CACHE_FLUSH, TLB_FLUSH,
        ATOMIC_EXCHANGE, LOCK_PREFIX, PAUSE,
        
        // Emulation-specific operations for retro gaming hardware
        GAMEBOY_OPS = 0x8000,
        GB_DAA, GB_SWAP_A, GB_RLD, GB_RRD,    // Game Boy specific instructions
        
        NES_OPS = 0x8100,
        NES_BRK, NES_RTI, NES_PHP, NES_PLP,   // NES 6502 specific instructions
        
        SNES_OPS = 0x8200,
        SNES_COP, SNES_MVN, SNES_MVP, SNES_BRL, // SNES 65816 specific instructions
        
        GBA_OPS = 0x8300,
        GBA_SWI, GBA_MSR, GBA_MRS,            // GBA ARM specific instructions
        
        // Profiling and debugging - Enhanced with performance counters
        PROFILE_START = 0xF000, PROFILE_END, PROFILE_MARK,
        TRACE_ENTER, TRACE_EXIT, TRACE_MEMORY,
        PERF_COUNTER_READ, PERF_COUNTER_RESET,
        DEBUG_PRINT, DEBUG_ASSERT,
        
        // Optimization hints for advanced JIT strategies
        OPTIMIZATION_HINTS = 0xF100,
        LIKELY_BRANCH, UNLIKELY_BRANCH, COLD_CODE, HOT_CODE,
        PREFETCH_READ, PREFETCH_WRITE, ASSUME_ALIGNED,
        LOOP_HINT, VECTORIZE_HINT, INLINE_HINT,
        PURE_FUNCTION, NO_ALIAS, RESTRICT_POINTER,
        
        // Custom instruction extension point
        CUSTOM_BASE = 0xFF00
    };

    /**
     * @brief Enhanced IR instruction with comprehensive optimization metadata
     */
    struct IRInstruction {
        IROpcode opcode;
        
        // Extended operand support for complex addressing modes
        u32 dest_reg = INVALID_REG;
        u32 src_reg1 = INVALID_REG;
        u32 src_reg2 = INVALID_REG;
        u32 src_reg3 = INVALID_REG;           // For fused operations
        u64 immediate = 0;
        Address address = 0;
        s32 displacement = 0;                  // For indexed addressing
        u8 scale = 1;                         // For scaled index addressing
        
        // Type and size information
        u8 data_size = 1;                     // 1, 2, 4, 8, 16 bytes
        bool is_signed = false;
        bool is_float = false;
        bool has_immediate = false;
        bool is_conditional = false;
        bool is_indirect = false;
        bool is_indexed = false;
        
        // Advanced optimization metadata
        bool is_hot = false;
        bool is_loop_invariant = false;
        bool is_pure = false;                 // No side effects
        bool is_commutative = false;
        bool is_associative = false;
        bool can_eliminate = false;           // Dead code elimination candidate
        bool can_vectorize = false;           // SIMD vectorization candidate
        bool can_parallelize = false;         // Multi-threading candidate
        
        // Execution frequency and branch prediction
        u64 execution_count = 0;
        f64 branch_probability = 0.5;
        f64 cache_miss_rate = 0.0;
        
        // Data flow analysis
        std::bitset<64> uses_registers;       // Supports up to 64 virtual registers
        std::bitset<64> defines_registers;
        std::bitset<32> uses_flags;           // Flag register dependencies
        std::bitset<32> defines_flags;
        std::vector<u32> memory_dependencies; // Memory address dependencies
        std::vector<u32> anti_dependencies;   // Write-after-read dependencies
        
        // Source location for debugging and profiling
        Address guest_address = 0;
        u32 guest_instruction = 0;
        u32 source_line = 0;                  // For debugging info
        
        // Cost estimation for optimization decisions
        u32 estimated_cycles = 1;
        u32 register_pressure = 0;           // Number of live registers
        f64 power_consumption = 1.0;          // Relative power cost
        
        static constexpr u32 INVALID_REG = 0xFFFFFFFF;
        static constexpr u32 FRAME_POINTER = 0xFFFFFFFE;
        static constexpr u32 STACK_POINTER = 0xFFFFFFFD;
        
        // Enhanced instruction classification
        bool IsMemoryOperation() const {
            return (opcode >= IROpcode::LOAD8 && opcode <= IROpcode::PREFETCH_NTA) ||
                   (opcode >= IROpcode::ATOMIC_LOAD && opcode <= IROpcode::ATOMIC_ADD);
        }
        
        bool IsControlFlow() const {
            return opcode >= IROpcode::JUMP && opcode <= IROpcode::COMPUTED_GOTO;
        }
        
        bool IsArithmetic() const {
            return (opcode >= IROpcode::ADD && opcode <= IROpcode::SSUB) ||
                   (opcode >= IROpcode::FADD && opcode <= IROpcode::D2F);
        }
        
        bool IsVectorOperation() const {
            return opcode >= IROpcode::VEC_ADD && opcode <= IROpcode::VEC_BLEND;
        }
        
        bool IsBitManipulation() const {
            return opcode >= IROpcode::AND && opcode <= IROpcode::INSERT;
        }
        
        bool IsFloatingPoint() const {
            return (opcode >= IROpcode::FADD && opcode <= IROpcode::D2F) || is_float;
        }
        
        bool ModifiesFlags() const {
            return IsArithmetic() || opcode == IROpcode::CMP || opcode == IROpcode::TEST ||
                   !defines_flags.none();
        }
        
        bool HasSideEffects() const {
            return !is_pure || IsMemoryOperation() || IsControlFlow() ||
                   opcode == IROpcode::SYSCALL || opcode == IROpcode::INTERRUPT;
        }
        
        bool CanSpeculativeExecute() const {
            return is_pure && !HasSideEffects() && !IsControlFlow();
        }
        
        // Cost estimation for register allocation
        u32 GetRegisterPressure() const {
            return static_cast<u32>(uses_registers.count() + defines_registers.count());
        }
        
        // Memory access pattern analysis
        bool IsSequentialAccess() const {
            return IsMemoryOperation() && displacement >= 0 && displacement <= 16;
        }
        
        bool IsRandomAccess() const {
            return IsMemoryOperation() && is_indirect;
        }
    };

    /**
     * @brief Advanced basic block with comprehensive analysis
     */
    struct BasicBlock {
        u32 id;
        u32 start_instruction;
        u32 end_instruction;
        std::vector<u32> predecessors;
        std::vector<u32> successors;
        
        // Loop analysis
        bool is_loop_header = false;
        bool is_loop_exit = false;
        u32 loop_depth = 0;
        u32 loop_id = INVALID_LOOP;
        u32 average_iterations = 0;
        
        // Execution frequency
        u64 execution_count = 0;
        f64 execution_frequency = 0.0;
        bool is_hot = false;
        bool is_cold = false;
        
        // Register usage analysis
        std::bitset<64> live_in_registers;
        std::bitset<64> live_out_registers;
        std::bitset<64> killed_registers;
        std::bitset<64> generated_registers;
        
        // Memory access patterns
        std::vector<Address> memory_reads;
        std::vector<Address> memory_writes;
        bool has_memory_dependency = false;
        
        // Optimization opportunities
        bool can_vectorize = false;
        bool can_unroll = false;
        bool can_inline = false;
        u32 vectorization_factor = 1;
        u32 unroll_factor = 1;
        
        static constexpr u32 INVALID_LOOP = 0xFFFFFFFF;
        
        bool IsHotBlock() const {
            return execution_count > 1000 || execution_frequency > 0.1;
        }
        
        bool IsColdBlock() const {
            return execution_count < 10 || execution_frequency < 0.001;
        }
        
        u32 GetRegisterPressure() const {
            return static_cast<u32>(live_in_registers.count());
        }
    };

    /**
     * @brief Sophisticated compilation unit with advanced optimization state
     */
    class CompilationUnit {
    public:
        Address start_address;
        Address end_address;
        u32 size_in_bytes;
        std::vector<IRInstruction> instructions;
        std::vector<BasicBlock> basic_blocks;
        std::vector<Address> branch_targets;
        std::vector<Address> call_targets;
        std::vector<Address> exception_handlers;
        
        // Execution and profiling statistics
        u64 execution_count = 0;
        u64 total_cycles = 0;
        u64 compilation_count = 0;
        f64 average_cycles_per_execution = 0.0;
        f64 speedup_factor = 1.0;
        std::chrono::nanoseconds compilation_time{0};
        std::chrono::nanoseconds optimization_time{0};
        
        // Optimization state and metadata
        bool is_optimized = false;
        u32 optimization_level = 0;
        u32 optimization_passes = 0;
        CompilationMode compilation_mode = CompilationMode::INTERPRETER;
        std::bitset<32> applied_optimizations;
        
        // Generated native code information
        void* native_code = nullptr;
        u32 native_code_size = 0;
        void* backup_code = nullptr;          // For deoptimization
        u32 backup_code_size = 0;
        bool has_deopt_points = false;
        std::vector<Address> deopt_guards;
        
        // Control flow and loop analysis
        struct LoopInfo {
            u32 header_block;
            std::vector<u32> body_blocks;
            std::vector<u32> exit_blocks;
            u32 depth;
            u32 trip_count;
            bool is_reducible;
            bool can_vectorize;
            bool can_unroll;
        };
        
        std::vector<LoopInfo> loops;
        std::vector<std::vector<u32>> dominance_tree;
        std::vector<std::vector<u32>> post_dominance_tree;
        
        // Memory access analysis
        struct MemoryAccessPattern {
            Address base_address;
            s32 stride;
            u32 access_count;
            bool is_sequential;
            bool is_predictable;
            std::vector<Address> accessed_addresses;
        };
        
        std::vector<MemoryAccessPattern> memory_patterns;
        
        // Resource requirements
        u32 required_registers = 0;
        u32 required_stack_space = 0;
        u32 required_cache_size = 0;
        bool uses_floating_point = false;
        bool uses_vector_units = false;
        
        CompilationUnit(Address start, Address end) 
            : start_address(start), end_address(end), size_in_bytes(end - start) {}
        
        ~CompilationUnit() {
            if (native_code) {
                FreeExecutableMemory(native_code, native_code_size);
            }
            if (backup_code) {
                FreeExecutableMemory(backup_code, backup_code_size);
            }
        }
        
        // Analysis and optimization methods
        void BuildControlFlowGraph();
        void AnalyzeDataFlow();
        void AnalyzeLoops();
        void AnalyzeMemoryAccess();
        void ComputeDominance();
        void ComputeLiveness();
        
        // Performance metrics
        f64 GetSpeedup() const;
        f64 GetCompilationOverhead() const;
        f64 GetCodeExpansionRatio() const;
        bool ShouldRecompile() const;
        bool ShouldDeoptimize() const;
        
        // Optimization candidate identification
        std::vector<u32> GetVectorizableCandidates() const;
        std::vector<u32> GetUnrollCandidates() const;
        std::vector<u32> GetInlineCandidates() const;
        
    private:
        void FreeExecutableMemory(void* memory, u32 size);
        void ComputeExecutionFrequencies();
        void IdentifyHotColdRegions();
    };

    /**
     * @brief Multi-level execution profiler with machine learning integration
     */
    class AdvancedExecutionProfiler {
    public:
        struct DetailedProfileData {
            // Basic execution statistics
            u64 execution_count = 0;
            u64 total_cycles = 0;
            f64 average_cycles = 0.0;
            f64 cycles_variance = 0.0;
            bool is_hot_spot = false;
            
            // Branch prediction statistics
            struct BranchStats {
                u64 taken_count = 0;
                u64 not_taken_count = 0;
                f64 taken_probability = 0.5;
                u32 consecutive_taken = 0;
                u32 consecutive_not_taken = 0;
                bool is_predictable = false;
            };
            std::unordered_map<Address, BranchStats> branch_data;
            
            // Memory access patterns
            struct MemoryStats {
                u64 read_count = 0;
                u64 write_count = 0;
                u64 cache_hits = 0;
                u64 cache_misses = 0;
                f64 temporal_locality = 0.0;
                f64 spatial_locality = 0.0;
                std::vector<Address> recent_accesses;
            };
            std::unordered_map<Address, MemoryStats> memory_data;
            
            // Function call patterns
            struct CallStats {
                u64 call_count = 0;
                u64 total_call_cycles = 0;
                f64 average_call_time = 0.0;
                std::unordered_map<Address, u64> callers;
                std::unordered_map<Address, u64> callees;
                bool is_recursive = false;
                u32 max_recursion_depth = 0;
            };
            std::unordered_map<Address, CallStats> call_data;
            
            // Loop characteristics
            struct LoopStats {
                u64 iteration_count = 0;
                u32 average_iterations = 0;
                u32 min_iterations = 0;
                u32 max_iterations = 0;
                f64 iteration_variance = 0.0;
                bool is_vectorizable = false;
                bool is_parallel = false;
            };
            std::unordered_map<Address, LoopStats> loop_data;
            
            // Resource utilization
            f64 cpu_utilization = 0.0;
            f64 memory_bandwidth_utilization = 0.0;
            f64 cache_utilization = 0.0;
            f64 branch_predictor_accuracy = 0.0;
        };
        
        explicit AdvancedExecutionProfiler(u32 history_size = 1000000);
        ~AdvancedExecutionProfiler();
        
        // Core profiling interface
        void RecordExecution(Address address, CycleCount cycles);
        void RecordBranch(Address address, Address target, bool taken);
        void RecordMemoryAccess(Address instruction, Address memory_addr, bool is_write, bool cache_hit);
        void RecordFunctionCall(Address from, Address to, CycleCount call_overhead);
        void RecordFunctionReturn(Address from, Address to, CycleCount total_cycles);
        void RecordLoop(Address loop_header, u32 iterations, CycleCount loop_cycles);
        void RecordCacheEvent(Address address, bool hit, u32 cache_level);
        
        // Advanced analysis methods
        DetailedProfileData GetDetailedProfile(Address address) const;
        std::vector<Address> GetHotSpots(u32 threshold = 1000) const;
        std::vector<Address> GetColdSpots(u32 threshold = 10) const;
        std::vector<Address> GetVectorizationCandidates() const;
        std::vector<Address> GetParallelizationCandidates() const;
        std::vector<Address> GetOptimizationCandidates() const;
        
        // Prediction and machine learning
        f64 PredictBranchProbability(Address address) const;
        f64 PredictLoopIterations(Address address) const;
        f64 PredictExecutionTime(Address start, Address end) const;
        std::vector<Address> PredictMemoryAccesses(Address address, u32 look_ahead = 10) const;
        
        // Performance analysis
        f64 GetBranchPredictionAccuracy() const;
        f64 GetCacheHitRatio() const;
        f64 GetMemoryLocalityScore() const;
        f64 GetParallelismFactor() const;
        
        // Profile management
        void Reset();
        void Checkpoint();
        void RestoreCheckpoint();
        bool SaveProfile(const std::string& filename) const;
        bool LoadProfile(const std::string& filename);
        void MergeProfile(const AdvancedExecutionProfiler& other);
        
        // Configuration
        void SetHotSpotThreshold(u32 threshold);
        void SetColdSpotThreshold(u32 threshold);
        void SetVectorizationThreshold(f64 threshold);
        void EnableMachineLearning(bool enable);
        void SetProfileDepth(u32 depth);
        
        // Real-time monitoring
        void StartRealTimeMonitoring();
        void StopRealTimeMonitoring();
        void SetMonitoringCallback(std::function<void(const DetailedProfileData&)> callback);
        
    private:
        std::unordered_map<Address, DetailedProfileData> profiles_;
        std::vector<std::pair<Address, CycleCount>> execution_history_;
        
        u32 hot_spot_threshold_ = 1000;
        u32 cold_spot_threshold_ = 10;
        f64 vectorization_threshold_ = 0.8;
        u32 profile_depth_ = 1000;
        u32 history_size_;
        bool machine_learning_enabled_ = false;
        bool real_time_monitoring_ = false;
        
        mutable std::shared_mutex mutex_;
        std::thread monitoring_thread_;
        std::condition_variable_any monitoring_cv_;
        std::function<void(const DetailedProfileData&)> monitoring_callback_;
        
        // Machine learning components
        struct MLModel {
            std::vector<f64> weights;
            std::vector<f64> biases;
            u32 input_size;
            u32 hidden_size;
            u32 output_size;
        };
        
        std::unique_ptr<MLModel> branch_predictor_model_;
        std::unique_ptr<MLModel> loop_predictor_model_;
        std::unique_ptr<MLModel> optimization_selector_model_;
        
        void UpdateMachineLearningModels();
        void TrainBranchPredictor();
        void TrainLoopPredictor();
        void TrainOptimizationSelector();
        f64 EvaluateMLModel(const MLModel& model, const std::vector<f64>& inputs) const;
        
        // Statistical analysis
        void UpdateStatistics(Address address, CycleCount cycles);
        void AnalyzeTemporalLocality(Address address);
        void AnalyzeSpatialLocality(Address address);
        void DetectAccessPatterns(Address address);
        
        // Background analysis thread
        void MonitoringThreadFunction();
        void PerformBackgroundAnalysis();
    };

} // namespace Emulator::JIT
