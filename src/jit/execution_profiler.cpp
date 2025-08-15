#include "jit/jit_compiler.hpp"  // Include for BasicExecutionProfiler
#include <iostream>
#include <algorithm>

namespace Emulator::JIT {

    // BasicExecutionProfiler Implementation
    BasicExecutionProfiler::BasicExecutionProfiler() = default;

    void BasicExecutionProfiler::RecordExecution(Core::Address address, Core::CycleCount cycles) {
        auto& entry = profiles_[address];
        entry.execution_count++;
        entry.total_cycles += cycles;
        entry.average_cycles = static_cast<Core::f64>(entry.total_cycles) / static_cast<Core::f64>(entry.execution_count);
        
        // Check if this is a hot spot
        entry.is_hot_spot = entry.execution_count >= hot_spot_threshold_;
    }

    void BasicExecutionProfiler::RecordBranch(Core::Address from, Core::Address to) {
        auto& entry = profiles_[from];
        
        // Add to branch targets if not already present
        auto it = std::find(entry.branch_targets.begin(), entry.branch_targets.end(), to);
        if (it == entry.branch_targets.end()) {
            entry.branch_targets.push_back(to);
        }
        
        // Increment branch count
        entry.branch_counts[to]++;
    }

    const BasicExecutionProfiler::ProfileData& BasicExecutionProfiler::GetProfile(Core::Address address) const {
        static ProfileData empty_profile{};
        auto it = profiles_.find(address);
        return (it != profiles_.end()) ? it->second : empty_profile;
    }

    std::vector<Core::Address> BasicExecutionProfiler::GetHotSpots(Core::u32 threshold) const {
        std::vector<Core::Address> hot_spots;
        
        for (const auto& [address, profile] : profiles_) {
            if (profile.execution_count >= threshold) {
                hot_spots.push_back(address);
            }
        }
        
        // Sort by execution count (descending)
        std::sort(hot_spots.begin(), hot_spots.end(),
            [this](Core::Address a, Core::Address b) {
                auto it_a = profiles_.find(a);
                auto it_b = profiles_.find(b);
                return it_a->second.execution_count > it_b->second.execution_count;
            });
        
        return hot_spots;
    }

    void BasicExecutionProfiler::UpdateHotSpots() {
        for (auto& [address, profile] : profiles_) {
            profile.is_hot_spot = profile.execution_count >= hot_spot_threshold_;
        }
    }

    void BasicExecutionProfiler::Reset() {
        profiles_.clear();
    }

} // namespace Emulator::JIT
