#pragma once

#include "core/types.hpp"
#include "cpu/modern_cpu.hpp"
#include "memory/memory.hpp"
#include "jit/advanced_dynarec.hpp"
#include <memory>
#include <vector>
#include <functional>
#include <atomic>
#include <thread>
#include <chrono>

namespace Emulator::Systems {
    /**
     * @brief System execution state
     */
    enum class SystemState : u8 {
        STOPPED,
        RUNNING,
        PAUSED,
        SINGLE_STEP,
        DEBUGGING,
        CRASHED,
        RESETTING
    };

    /**
     * @brief System performance monitoring
     */
    struct SystemMetrics {
        u64 frames_rendered = 0;
        u64 instructions_executed = 0;
        u64 cycles_executed = 0;
        f64 current_fps = 0.0;
        f64 average_fps = 0.0;
        f64 cpu_utilization = 0.0;
        f64 emulation_speed = 1.0; // 1.0 = 100% speed
        std::chrono::nanoseconds frame_time{0};
        std::chrono::nanoseconds emulation_time{0};
        
        // JIT statistics
        u64 jit_compilations = 0;
        f64 jit_speedup = 1.0;
        u32 compiled_functions = 0;
        
        // Memory statistics
        u64 memory_reads = 0;
        u64 memory_writes = 0;
        f64 cache_hit_ratio = 0.0;
        
        void Reset() {
            *this = SystemMetrics{};
        }
        
        std::string GenerateReport() const;
    };

    /**
     * @brief Enhanced system interface with modern emulation features
     */
    class IEnhancedSystem {
    public:
        virtual ~IEnhancedSystem() = default;
        
        // Core system control
        virtual void Initialize() = 0;
        virtual void Reset(bool hard_reset = true) = 0;
        virtual void Shutdown() = 0;
        
        // Execution control
        virtual void Run() = 0;
        virtual void Stop() = 0;
        virtual void Pause() = 0;
        virtual void Resume() = 0;
        virtual void Step() = 0; // Single step
        virtual void StepFrame() = 0; // Step one frame
        
        // State management
        virtual SystemState GetState() const = 0;
        virtual void SetState(SystemState state) = 0;
        virtual bool SaveState(std::vector<u8>& state_data) const = 0;
        virtual bool LoadState(const std::vector<u8>& state_data) = 0;
        
        // ROM/Game loading
        virtual bool LoadROM(const std::vector<u8>& rom_data) = 0;
        virtual bool LoadROM(const std::string& file_path) = 0;
        virtual void UnloadROM() = 0;
        virtual bool IsROMLoaded() const = 0;
        
        // Execution modes
        virtual void SetExecutionMode(CPU::ExecutionMode mode) = 0;
        virtual CPU::ExecutionMode GetExecutionMode() const = 0;
        
        // Speed control
        virtual void SetEmulationSpeed(f64 speed) = 0; // 1.0 = normal, 2.0 = 2x speed
        virtual f64 GetEmulationSpeed() const = 0;
        virtual void SetFrameRate(u32 fps) = 0;
        virtual u32 GetFrameRate() const = 0;
        
        // Performance monitoring
        virtual SystemMetrics GetMetrics() const = 0;
        virtual void ResetMetrics() = 0;
        
        // Component access
        virtual CPU::IAdvancedCPU* GetCPU() = 0;
        virtual Memory::IMemory* GetMemory() = 0;
        virtual const CPU::IAdvancedCPU* GetCPU() const = 0;
        virtual const Memory::IMemory* GetMemory() const = 0;
        
        // Debugging support
        virtual void EnableDebugMode(bool enable) = 0;
        virtual bool IsDebugModeEnabled() const = 0;
        virtual void SetDebugCallback(std::function<void(const std::string&)> callback) = 0;
        
        // System information
        virtual std::string GetSystemName() const = 0;
        virtual std::string GetSystemVersion() const = 0;
        virtual std::vector<std::string> GetSupportedFeatures() const = 0;
        
        // Configuration
        virtual void SetConfigParameter(const std::string& key, const std::string& value) = 0;
        virtual std::string GetConfigParameter(const std::string& key) const = 0;
        
        // Callbacks
        virtual void SetFrameCallback(std::function<void()> callback) = 0;
        virtual void SetVBlankCallback(std::function<void()> callback) = 0;
        virtual void SetAudioCallback(std::function<void(const std::vector<f32>&)> callback) = 0;
    };

    /**
     * @brief Enhanced NES system with modern features
     */
    class EnhancedNESSystem : public IEnhancedSystem {
    public:
        EnhancedNESSystem();
        ~EnhancedNESSystem() override;
        
        // IEnhancedSystem implementation
        void Initialize() override;
        void Reset(bool hard_reset = true) override;
        void Shutdown() override;
        
        void Run() override;
        void Stop() override;
        void Pause() override;
        void Resume() override;
        void Step() override;
        void StepFrame() override;
        
        SystemState GetState() const override { return current_state_; }
        void SetState(SystemState state) override;
        bool SaveState(std::vector<u8>& state_data) const override;
        bool LoadState(const std::vector<u8>& state_data) override;
        
        bool LoadROM(const std::vector<u8>& rom_data) override;
        bool LoadROM(const std::string& file_path) override;
        void UnloadROM() override;
        bool IsROMLoaded() const override { return rom_loaded_; }
        
        void SetExecutionMode(CPU::ExecutionMode mode) override;
        CPU::ExecutionMode GetExecutionMode() const override;
        
        void SetEmulationSpeed(f64 speed) override { emulation_speed_ = speed; }
        f64 GetEmulationSpeed() const override { return emulation_speed_; }
        void SetFrameRate(u32 fps) override { target_fps_ = fps; }
        u32 GetFrameRate() const override { return target_fps_; }
        
        SystemMetrics GetMetrics() const override { return metrics_; }
        void ResetMetrics() override { metrics_.Reset(); }
        
        CPU::IAdvancedCPU* GetCPU() override { return cpu_.get(); }
        Memory::IMemory* GetMemory() override { return memory_.get(); }
        const CPU::IAdvancedCPU* GetCPU() const override { return cpu_.get(); }
        const Memory::IMemory* GetMemory() const override { return memory_.get(); }
        
        void EnableDebugMode(bool enable) override { debug_mode_ = enable; }
        bool IsDebugModeEnabled() const override { return debug_mode_; }
        void SetDebugCallback(std::function<void(const std::string&)> callback) override;
        
        std::string GetSystemName() const override { return "Enhanced NES"; }
        std::string GetSystemVersion() const override { return "2.0"; }
        std::vector<std::string> GetSupportedFeatures() const override;
        
        void SetConfigParameter(const std::string& key, const std::string& value) override;
        std::string GetConfigParameter(const std::string& key) const override;
        
        void SetFrameCallback(std::function<void()> callback) override { frame_callback_ = callback; }
        void SetVBlankCallback(std::function<void()> callback) override { vblank_callback_ = callback; }
        void SetAudioCallback(std::function<void(const std::vector<f32>&)> callback) override { audio_callback_ = callback; }
        
        // NES-specific features
        void SetRegion(bool is_pal) { is_pal_region_ = is_pal; }
        bool IsPALRegion() const { return is_pal_region_; }
        
        void EnableFourScore(bool enable) { four_score_enabled_ = enable; }
        void SetController(u8 port, std::shared_ptr<class IController> controller);
        
        // Advanced NES features
        void EnableMapperAutoDetection(bool enable) { auto_detect_mapper_ = enable; }
        void SetMapper(u16 mapper_id);
        u16 GetMapper() const { return current_mapper_; }
        
        void EnablePPUEnhancements(bool enable) { ppu_enhancements_ = enable; }
        void EnableAPUEnhancements(bool enable) { apu_enhancements_ = enable; }
        
    private:
        // Core components
        std::unique_ptr<CPU::MOS6502> cpu_;
        std::unique_ptr<Memory::MMU> memory_;
        std::unique_ptr<class EnhancedPPU> ppu_;
        std::unique_ptr<class EnhancedAPU> apu_;
        
        // Memory regions
        std::unique_ptr<Memory::ROM> prg_rom_;
        std::unique_ptr<Memory::ROM> chr_rom_;
        std::unique_ptr<Memory::RAM> internal_ram_;
        std::unique_ptr<Memory::RAM> vram_;
        std::unique_ptr<Memory::RAM> oam_;
        
        // Mappers
        std::unique_ptr<class IMapper> current_mapper_impl_;
        u16 current_mapper_ = 0;
        bool auto_detect_mapper_ = true;
        
        // Controllers
        std::array<std::shared_ptr<class IController>, 4> controllers_;
        bool four_score_enabled_ = false;
        
        // System state
        std::atomic<SystemState> current_state_{SystemState::STOPPED};
        bool rom_loaded_ = false;
        bool is_pal_region_ = false;
        bool debug_mode_ = false;
        
        // Timing and performance
        u32 target_fps_ = 60;
        f64 emulation_speed_ = 1.0;
        std::chrono::high_resolution_clock::time_point last_frame_time_;
        std::chrono::nanoseconds frame_duration_{16666667}; // 60 FPS
        
        // Execution thread
        std::thread execution_thread_;
        std::atomic<bool> execution_active_{false};
        
        // Performance metrics
        mutable SystemMetrics metrics_;
        std::chrono::high_resolution_clock::time_point metrics_start_time_;
        
        // Configuration
        std::unordered_map<std::string, std::string> config_;
        
        // Enhancement flags
        bool ppu_enhancements_ = true;
        bool apu_enhancements_ = true;
        bool jit_enabled_ = true;
        
        // Callbacks
        std::function<void()> frame_callback_;
        std::function<void()> vblank_callback_;
        std::function<void(const std::vector<f32>&)> audio_callback_;
        std::function<void(const std::string&)> debug_callback_;
        
        // Internal methods
        void ExecutionLoop();
        void RunSingleFrame();
        void UpdateMetrics();
        void InitializeMemoryMap();
        void InitializeDefaultConfig();
        void SetupMapperForROM(const std::vector<u8>& rom_data);
        u16 DetectMapper(const std::vector<u8>& rom_data);
        void SynchronizeTiming();
        
        // Debug support
        void LogDebugMessage(const std::string& message);
        void HandleBreakpoint();
        
        // ROM parsing
        struct INESHeader {
            char signature[4];
            u8 prg_rom_size;
            u8 chr_rom_size;
            u8 flags6;
            u8 flags7;
            u8 prg_ram_size;
            u8 flags9;
            u8 flags10;
            char padding[5];
        };
        
        bool ParseINESHeader(const std::vector<u8>& rom_data, INESHeader& header);
        bool ValidateROM(const std::vector<u8>& rom_data);
    };

    /**
     * @brief Enhanced Game Boy system
     */
    class EnhancedGameBoySystem : public IEnhancedSystem {
    public:
        EnhancedGameBoySystem(bool is_color = false);
        ~EnhancedGameBoySystem() override;
        
        // IEnhancedSystem implementation
        void Initialize() override;
        void Reset(bool hard_reset = true) override;
        void Shutdown() override;
        
        void Run() override;
        void Stop() override;
        void Pause() override;
        void Resume() override;
        void Step() override;
        void StepFrame() override;
        
        SystemState GetState() const override { return current_state_; }
        void SetState(SystemState state) override;
        bool SaveState(std::vector<u8>& state_data) const override;
        bool LoadState(const std::vector<u8>& state_data) override;
        
        bool LoadROM(const std::vector<u8>& rom_data) override;
        bool LoadROM(const std::string& file_path) override;
        void UnloadROM() override;
        bool IsROMLoaded() const override { return rom_loaded_; }
        
        void SetExecutionMode(CPU::ExecutionMode mode) override;
        CPU::ExecutionMode GetExecutionMode() const override;
        
        void SetEmulationSpeed(f64 speed) override { emulation_speed_ = speed; }
        f64 GetEmulationSpeed() const override { return emulation_speed_; }
        void SetFrameRate(u32 fps) override { target_fps_ = fps; }
        u32 GetFrameRate() const override { return target_fps_; }
        
        SystemMetrics GetMetrics() const override { return metrics_; }
        void ResetMetrics() override { metrics_.Reset(); }
        
        CPU::IAdvancedCPU* GetCPU() override { return cpu_.get(); }
        Memory::IMemory* GetMemory() override { return memory_.get(); }
        const CPU::IAdvancedCPU* GetCPU() const override { return cpu_.get(); }
        const Memory::IMemory* GetMemory() const override { return memory_.get(); }
        
        void EnableDebugMode(bool enable) override { debug_mode_ = enable; }
        bool IsDebugModeEnabled() const override { return debug_mode_; }
        void SetDebugCallback(std::function<void(const std::string&)> callback) override;
        
        std::string GetSystemName() const override;
        std::string GetSystemVersion() const override { return "2.0"; }
        std::vector<std::string> GetSupportedFeatures() const override;
        
        void SetConfigParameter(const std::string& key, const std::string& value) override;
        std::string GetConfigParameter(const std::string& key) const override;
        
        void SetFrameCallback(std::function<void()> callback) override { frame_callback_ = callback; }
        void SetVBlankCallback(std::function<void()> callback) override { vblank_callback_ = callback; }
        void SetAudioCallback(std::function<void(const std::vector<f32>&)> callback) override { audio_callback_ = callback; }
        
        // Game Boy specific features
        bool IsColorSystem() const { return is_color_system_; }
        void SetColorPalette(u8 palette_id, const std::array<u32, 4>& colors);
        void EnableBootROM(bool enable) { boot_rom_enabled_ = enable; }
        void LoadBootROM(const std::vector<u8>& boot_rom);
        
        // Enhanced features
        void EnableColorCorrection(bool enable) { color_correction_enabled_ = enable; }
        void EnablePrinterSupport(bool enable) { printer_support_enabled_ = enable; }
        void EnableRTCSupport(bool enable) { rtc_support_enabled_ = enable; }
        
    private:
        // Core components
        std::unique_ptr<CPU::SharpLR35902> cpu_;
        std::unique_ptr<Memory::MMU> memory_;
        std::unique_ptr<class GameBoyPPU> ppu_;
        std::unique_ptr<class GameBoyAPU> apu_;
        std::unique_ptr<class GameBoyTimer> timer_;
        
        // Memory regions
        std::unique_ptr<Memory::ROM> game_rom_;
        std::unique_ptr<Memory::RAM> work_ram_;
        std::unique_ptr<Memory::RAM> video_ram_;
        std::unique_ptr<Memory::RAM> oam_;
        std::unique_ptr<Memory::RAM> high_ram_;
        
        // Cartridge
        std::unique_ptr<class IGameBoyCartridge> cartridge_;
        
        // System configuration
        bool is_color_system_ = false;
        bool rom_loaded_ = false;
        bool debug_mode_ = false;
        bool boot_rom_enabled_ = false;
        
        // Enhanced features
        bool color_correction_enabled_ = true;
        bool printer_support_enabled_ = false;
        bool rtc_support_enabled_ = true;
        
        // System state
        std::atomic<SystemState> current_state_{SystemState::STOPPED};
        
        // Timing and performance
        u32 target_fps_ = 60;
        f64 emulation_speed_ = 1.0;
        std::chrono::high_resolution_clock::time_point last_frame_time_;
        
        // Execution thread
        std::thread execution_thread_;
        std::atomic<bool> execution_active_{false};
        
        // Performance metrics
        mutable SystemMetrics metrics_;
        
        // Configuration
        std::unordered_map<std::string, std::string> config_;
        
        // Callbacks
        std::function<void()> frame_callback_;
        std::function<void()> vblank_callback_;
        std::function<void(const std::vector<f32>&)> audio_callback_;
        std::function<void(const std::string&)> debug_callback_;
        
        // Boot ROM
        std::vector<u8> boot_rom_data_;
        
        // Internal methods
        void ExecutionLoop();
        void RunSingleFrame();
        void UpdateMetrics();
        void InitializeMemoryMap();
        void InitializeDefaultConfig();
        void SetupCartridge(const std::vector<u8>& rom_data);
        void SynchronizeTiming();
        
        // ROM parsing
        struct GameBoyHeader {
            u8 entry_point[4];
            u8 nintendo_logo[48];
            char title[16];
            char manufacturer_code[4];
            u8 cgb_flag;
            char new_licensee_code[2];
            u8 sgb_flag;
            u8 cartridge_type;
            u8 rom_size;
            u8 ram_size;
            u8 destination_code;
            u8 old_licensee_code;
            u8 version_number;
            u8 header_checksum;
            u16 global_checksum;
        };
        
        bool ParseGameBoyHeader(const std::vector<u8>& rom_data, GameBoyHeader& header);
        bool ValidateChecksum(const std::vector<u8>& rom_data, const GameBoyHeader& header);
    };

    /**
     * @brief System factory for creating emulator instances
     */
    class SystemFactory {
    public:
        enum class SystemType {
            NES,
            GAME_BOY,
            GAME_BOY_COLOR,
            SNES,       // Future implementation
            GBA,        // Future implementation
            GENESIS     // Future implementation
        };
        
        static std::unique_ptr<IEnhancedSystem> CreateSystem(SystemType type);
        static std::vector<SystemType> GetSupportedSystems();
        static std::string GetSystemName(SystemType type);
        static bool IsSystemSupported(SystemType type);
        
        // Auto-detection from ROM data
        static SystemType DetectSystemFromROM(const std::vector<u8>& rom_data);
        static std::unique_ptr<IEnhancedSystem> CreateSystemFromROM(const std::vector<u8>& rom_data);
    };
}
