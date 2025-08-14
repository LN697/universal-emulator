#pragma once

#include "core/types.hpp"
#include <vector>
#include <string>
#include <memory>

namespace Emulator::Core {
    /**
     * @brief Base class for all emulated components
     * 
     * Provides common interface for initialization, reset, stepping,
     * and state management for all system components.
     */
    class Component {
    public:
        explicit Component(const std::string& name);
        virtual ~Component() = default;
        
        // Core lifecycle methods
        virtual bool Initialize() = 0;
        virtual void Reset() = 0;
        virtual void Shutdown() = 0;
        
        // Execution methods
        virtual CycleCount Step(CycleCount cycles) = 0;
        virtual void SyncWithCPU([[maybe_unused]] CycleCount cpu_cycles) {}
        
        // State management
        virtual bool SaveState(std::vector<u8>& state) const = 0;
        virtual bool LoadState(const std::vector<u8>& state) = 0;
        virtual size_t GetStateSize() const = 0;
        
        // Debugging and inspection
        virtual std::string GetDebugInfo() const { return name_; }
        virtual void SetBreakpoint([[maybe_unused]] Address address) {}
        virtual void ClearBreakpoint([[maybe_unused]] Address address) {}
        
        // Component information
        const std::string& GetName() const { return name_; }
        bool IsInitialized() const { return initialized_; }
        
        // Power management
        virtual void PowerOn() { powered_on_ = true; }
        virtual void PowerOff() { powered_on_ = false; Reset(); }
        bool IsPoweredOn() const { return powered_on_; }
        
    protected:
        std::string name_;
        bool initialized_ = false;
        bool powered_on_ = false;
        CycleCount total_cycles_ = 0;
        
        void SetInitialized(bool initialized) { initialized_ = initialized; }
    };
    
    /**
     * @brief Base system class that manages all components
     */
    class EmulatorSystem {
    public:
        explicit EmulatorSystem(const std::string& system_name);
        virtual ~EmulatorSystem() = default;
        
        // System lifecycle
        virtual bool Initialize() = 0;
        virtual void Reset() = 0;
        virtual void Shutdown() = 0;
        
        // Execution control
        virtual void Run() = 0;
        virtual void Pause() = 0;
        virtual void Step() = 0;
        virtual void Stop() = 0;
        
        // ROM/cartridge management
        virtual bool LoadROM(const std::string& rom_path) = 0;
        virtual void UnloadROM() = 0;
        
        // State management
        virtual bool SaveState(const std::string& file_path) const = 0;
        virtual bool LoadState(const std::string& file_path) = 0;
        
        // System information
        const std::string& GetSystemName() const { return system_name_; }
        SystemState GetState() const { return state_; }
        
        // Component registration
        void RegisterComponent(std::shared_ptr<Component> component);
        std::shared_ptr<Component> GetComponent(const std::string& name);
        
        // Performance metrics
        f64 GetFrameRate() const { return frame_rate_; }
        f64 GetCPUUsage() const { return cpu_usage_; }
        CycleCount GetTotalCycles() const { return total_cycles_; }
        
    protected:
        std::string system_name_;
        SystemState state_ = SystemState::STOPPED;
        std::vector<std::shared_ptr<Component>> components_;
        
        // Performance tracking
        f64 frame_rate_ = 0.0;
        f64 cpu_usage_ = 0.0;
        CycleCount total_cycles_ = 0;
        Timestamp last_frame_time_;
        
        void SetState(SystemState new_state) { state_ = new_state; }
        void UpdatePerformanceMetrics();
    };
}
