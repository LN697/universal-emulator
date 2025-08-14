#pragma once

#include "core/types.hpp"
#include <vector>
#include <unordered_map>
#include <memory>
#include <functional>

namespace Emulator::JIT {
    /**
     * @brief Executable code block
     */
    struct CodeBlock {
        Core::Address start_address;
        Core::Address end_address;
        Core::u32 instruction_count;
        void* native_code = nullptr;
        Core::u32 native_size = 0;
        Core::u64 execution_count = 0;
        Core::u64 compile_time = 0;
        bool is_optimized = false;
        
        CodeBlock(Core::Address start, Core::Address end)
            : start_address(start), end_address(end), instruction_count(0) {}
            
        ~CodeBlock() {
            if (native_code) {
                FreeExecutableMemory(native_code, native_size);
            }
        }
        
        bool Contains(Core::Address address) const {
            return address >= start_address && address < end_address;
        }
        
    private:
        void FreeExecutableMemory(void* ptr, Core::u32 size);
    };
    
    /**
     * @brief Intermediate representation instruction
     */
    struct IRInstruction {
        enum class Type : Core::u8 {
            // Arithmetic
            ADD, SUB, MUL, DIV, MOD,
            AND, OR, XOR, NOT, SHL, SHR,
            
            // Memory operations
            LOAD, STORE, LOAD_IMM,
            
            // Control flow
            JUMP, JUMP_CONDITIONAL, CALL, RETURN,
            
            // Comparisons
            CMP, TEST,
            
            // Register operations
            MOV, PUSH, POP,
            
            // Special
            NOP, HALT, INTERRUPT,
            
            // Optimization hints
            LOOP_START, LOOP_END, HOT_PATH
        };
        
        Type type;
        Core::u32 dest_reg = 0;
        Core::u32 src_reg1 = 0;
        Core::u32 src_reg2 = 0;
        Core::u32 immediate = 0;
        Core::Address address = 0;
        bool has_immediate = false;
        bool has_address = false;
        
        // Metadata for optimization
        bool is_hot = false;
        Core::u32 execution_count = 0;
        std::vector<Core::u32> dependencies;
        
        IRInstruction(Type t) : type(t) {}
    };
    
    /**
     * @brief Binary translator interface
     */
    class IBinaryTranslator {
    public:
        virtual ~IBinaryTranslator() = default;
        
        virtual std::vector<IRInstruction> TranslateBlock(
            Core::Address start_address, 
            const std::vector<Core::u8>& code
        ) = 0;
        
        virtual bool CanTranslate(Core::u32 opcode) const = 0;
        virtual Core::u8 GetInstructionLength(Core::u32 opcode) const = 0;
    };
    
    /**
     * @brief Code optimizer
     */
    class CodeOptimizer {
    public:
        struct OptimizationStats {
            Core::u32 instructions_removed = 0;
            Core::u32 redundant_moves = 0;
            Core::u32 constant_folds = 0;
            Core::u32 dead_code_eliminations = 0;
            Core::u32 loop_optimizations = 0;
        };
        
        explicit CodeOptimizer(bool aggressive_optimization = false);
        
        std::vector<IRInstruction> Optimize(const std::vector<IRInstruction>& ir);
        const OptimizationStats& GetStats() const { return stats_; }
        void ResetStats() { stats_ = {}; }
        
        // Optimization passes
        void EnableConstantFolding(bool enable) { constant_folding_ = enable; }
        void EnableDeadCodeElimination(bool enable) { dead_code_elimination_ = enable; }
        void EnableLoopOptimization(bool enable) { loop_optimization_ = enable; }
        void EnableRegisterCoalescing(bool enable) { register_coalescing_ = enable; }
        
    private:
        bool aggressive_optimization_;
        bool constant_folding_ = true;
        bool dead_code_elimination_ = true;
        bool loop_optimization_ = true;
        bool register_coalescing_ = true;
        
        OptimizationStats stats_;
        
        // Optimization passes
        std::vector<IRInstruction> ConstantFolding(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> DeadCodeElimination(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> LoopOptimization(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> RegisterCoalescing(const std::vector<IRInstruction>& ir);
        std::vector<IRInstruction> PeepholeOptimization(const std::vector<IRInstruction>& ir);
        
        // Helper methods
        bool IsDeadInstruction(const IRInstruction& instr, 
                              const std::vector<IRInstruction>& remaining) const;
        bool CanFoldConstants(const IRInstruction& instr) const;
        Core::u32 FoldConstantOperation(IRInstruction::Type op, Core::u32 a, Core::u32 b) const;
    };
    
    /**
     * @brief Native code generator interface
     */
    class INativeCodeGenerator {
    public:
        virtual ~INativeCodeGenerator() = default;
        
        struct CompilationResult {
            void* code = nullptr;
            Core::u32 size = 0;
            bool success = false;
            std::string error_message;
        };
        
        virtual CompilationResult Compile(const std::vector<IRInstruction>& ir) = 0;
        virtual bool IsSupported() const = 0;
        virtual std::string GetArchitecture() const = 0;
    };
    
    /**
     * @brief Basic execution profiler for JIT optimization
     */
    class BasicExecutionProfiler {
    public:
        struct ProfileData {
            Core::u64 execution_count = 0;
            Core::u64 total_cycles = 0;
            Core::f64 average_cycles = 0.0;
            bool is_hot_spot = false;
            std::vector<Core::Address> branch_targets;
            std::unordered_map<Core::Address, Core::u32> branch_counts;
        };
        
        BasicExecutionProfiler();
        
        void RecordExecution(Core::Address address, Core::CycleCount cycles);
        void RecordBranch(Core::Address from, Core::Address to);
        
        const ProfileData& GetProfile(Core::Address address) const;
        std::vector<Core::Address> GetHotSpots(Core::u32 threshold = 1000) const;
        
        void Reset();
        void SetHotSpotThreshold(Core::u32 threshold) { hot_spot_threshold_ = threshold; }
        
    private:
        std::unordered_map<Core::Address, ProfileData> profiles_;
        Core::u32 hot_spot_threshold_ = 1000;
        
        void UpdateHotSpots();
    };
    
    /**
     * @brief JIT compilation cache
     */
    class CompilationCache {
    public:
        explicit CompilationCache(Core::u32 max_size = 1024);
        
        void Store(Core::Address address, std::shared_ptr<CodeBlock> block);
        std::shared_ptr<CodeBlock> Lookup(Core::Address address);
        void Invalidate(Core::Address address);
        void Clear();
        
        Core::u32 GetSize() const { return static_cast<Core::u32>(cache_.size()); }
        Core::u32 GetMaxSize() const { return max_size_; }
        void SetMaxSize(Core::u32 size);
        
        // Cache statistics
        Core::u64 GetHitCount() const { return hit_count_; }
        Core::u64 GetMissCount() const { return miss_count_; }
        Core::f64 GetHitRatio() const;
        
    private:
        std::unordered_map<Core::Address, std::shared_ptr<CodeBlock>> cache_;
        Core::u32 max_size_;
        Core::u64 hit_count_ = 0;
        Core::u64 miss_count_ = 0;
        
        void EvictLRU();
    };
    
    /**
     * @brief Just-In-Time compiler
     */
    class JITCompiler {
    public:
        struct CompilerStats {
            Core::u32 blocks_compiled = 0;
            Core::u32 compilation_failures = 0;
            Core::u64 total_compile_time = 0;
            Core::u64 total_execution_time = 0;
            Core::f64 speedup_ratio = 1.0;
        };
        
        explicit JITCompiler(
            std::unique_ptr<IBinaryTranslator> translator,
            std::unique_ptr<INativeCodeGenerator> generator
        );
        
        // Compilation
        std::shared_ptr<CodeBlock> CompileBlock(
            Core::Address start_address, 
            const std::vector<Core::u8>& code
        );
        
        bool CanCompile(Core::Address address) const;
        void InvalidateCode(Core::Address address);
        void ClearCache();
        
        // Execution
        void* GetCompiledCode(Core::Address address);
        bool IsCompiled(Core::Address address) const;
        
        // Configuration
        void SetOptimizationLevel(Core::u8 level);
        void SetAggressiveOptimization(bool enable);
        void SetProfilingEnabled(bool enable);
        
        // Statistics
        const CompilerStats& GetStats() const { return stats_; }
        void ResetStats() { stats_ = {}; }
        
        // Adaptive optimization
        void EnableAdaptiveOptimization(bool enable) { adaptive_optimization_ = enable; }
        void SetRecompilationThreshold(Core::u32 threshold) { recompilation_threshold_ = threshold; }
        
    private:
        std::unique_ptr<IBinaryTranslator> translator_;
        std::unique_ptr<INativeCodeGenerator> generator_;
        std::unique_ptr<CodeOptimizer> optimizer_;
        std::unique_ptr<BasicExecutionProfiler> profiler_;
        std::unique_ptr<CompilationCache> cache_;
        
        CompilerStats stats_;
        
        // Configuration
        Core::u8 optimization_level_ = 2;
        bool aggressive_optimization_ = false;
        bool profiling_enabled_ = true;
        bool adaptive_optimization_ = true;
        Core::u32 recompilation_threshold_ = 10000;
        
        // Helper methods
        std::shared_ptr<CodeBlock> CompileWithOptimization(
            Core::Address start_address,
            const std::vector<IRInstruction>& ir
        );
        
        void UpdateStatistics(const std::shared_ptr<CodeBlock>& block, Core::u64 compile_time);
        bool ShouldRecompile(const std::shared_ptr<CodeBlock>& block) const;
    };
    
    /**
     * @brief Dynamic recompiler interface
     */
    class IDynamicRecompiler {
    public:
        virtual ~IDynamicRecompiler() = default;
        
        virtual bool Initialize() = 0;
        virtual void Shutdown() = 0;
        
        virtual void* CompileFunction(Core::Address start_address, Core::u32 max_instructions) = 0;
        virtual void InvalidateFunction(Core::Address address) = 0;
        virtual void InvalidateRegion(Core::Address start, Core::Address end) = 0;
        
        virtual bool IsCompiled(Core::Address address) const = 0;
        virtual void SetMemoryCallback(std::function<Core::u8(Core::Address)> read_callback) = 0;
        
        virtual void EnableProfiling(bool enable) = 0;
        virtual void SetOptimizationLevel(Core::u8 level) = 0;
    };
    
    /**
     * @brief Generic dynamic recompiler implementation
     */
    class GenericDynamicRecompiler : public IDynamicRecompiler {
    public:
        explicit GenericDynamicRecompiler(
            std::unique_ptr<IBinaryTranslator> translator,
            std::unique_ptr<INativeCodeGenerator> generator
        );
        
        bool Initialize() override;
        void Shutdown() override;
        
        void* CompileFunction(Core::Address start_address, Core::u32 max_instructions) override;
        void InvalidateFunction(Core::Address address) override;
        void InvalidateRegion(Core::Address start, Core::Address end) override;
        
        bool IsCompiled(Core::Address address) const override;
        void SetMemoryCallback(std::function<Core::u8(Core::Address)> read_callback) override;
        
        void EnableProfiling(bool enable) override;
        void SetOptimizationLevel(Core::u8 level) override;
        
        // Additional features
        void SetBlockSizeLimit(Core::u32 limit) { max_block_size_ = limit; }
        void SetCacheSize(Core::u32 size);
        
        const JITCompiler::CompilerStats& GetCompilerStats() const;
        const BasicExecutionProfiler& GetProfiler() const { return *profiler_; }
        
    private:
        std::unique_ptr<JITCompiler> jit_compiler_;
        std::unique_ptr<BasicExecutionProfiler> profiler_;
        std::function<Core::u8(Core::Address)> memory_callback_;
        
        Core::u32 max_block_size_ = 100;
        bool initialized_ = false;
        
        std::vector<Core::u8> ReadCodeBlock(Core::Address start_address, Core::u32 max_instructions);
        Core::u32 DetermineBlockSize(Core::Address start_address, Core::u32 max_instructions);
    };
    
    /**
     * @brief Platform-specific implementations
     */
    namespace Platform {
        // Forward declarations for platform-specific implementations
        class X86CodeGenerator;
        class X64CodeGenerator;
        class ARMCodeGenerator;
        class ARM64CodeGenerator;
        
        // Factory function
        std::unique_ptr<INativeCodeGenerator> CreateNativeCodeGenerator();
        bool IsJITSupported();
        std::string GetSupportedArchitecture();
    }
}
