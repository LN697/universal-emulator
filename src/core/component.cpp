#include "core/component.hpp"
#include <algorithm>
#include <iostream>

namespace Emulator::Core {
    Component::Component(const std::string& name) : name_(name) {}
    
    bool Component::Initialize() {
        initialized_ = true;
        return true;
    }
    
    void Component::Reset() {
        // Default implementation - can be overridden by derived classes
    }
    
    void Component::Shutdown() {
        initialized_ = false;
    }
    
    EmulatorSystem::EmulatorSystem(const std::string& system_name) 
        : system_name_(system_name) {
        last_frame_time_ = std::chrono::high_resolution_clock::now();
    }
    
    void EmulatorSystem::RegisterComponent(std::shared_ptr<Component> component) {
        if (component) {
            components_.push_back(component);
        }
    }
    
    std::shared_ptr<Component> EmulatorSystem::GetComponent(const std::string& name) {
        auto it = std::find_if(components_.begin(), components_.end(),
            [&name](const std::shared_ptr<Component>& comp) {
                return comp->GetName() == name;
            });
        
        return (it != components_.end()) ? *it : nullptr;
    }
    
    void EmulatorSystem::UpdatePerformanceMetrics() {
        auto current_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(
            current_time - last_frame_time_).count();
        
        if (duration > 0) {
            frame_rate_ = 1000000.0 / static_cast<double>(duration); // Convert to Hz
        }
        
        last_frame_time_ = current_time;
        
        // Calculate CPU usage based on cycle count and elapsed time
        // This is a simplified calculation
        if (total_cycles_ > 0 && duration > 0) {
            cpu_usage_ = (static_cast<double>(total_cycles_) * 1000000.0) / 
                        (static_cast<double>(duration) * 1000000.0); // Normalize to 0-1 range
            cpu_usage_ = std::min(cpu_usage_, 1.0);
        }
    }
}
