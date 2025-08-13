#include "jit/advanced_dynarec.hpp"
#include <iostream>

namespace Emulator::JIT {

    ExecutionProfiler::ExecutionProfiler() = default;

    ExecutionProfiler::~ExecutionProfiler() = default;

    void ExecutionProfiler::RecordExecution(Core::Address address, Core::u64 cycles) {
        auto& entry = profiles_[address];
        entry.execution_count++;
        entry.total_cycles += cycles;
        entry.last_execution = std::chrono::high_resolution_clock::now();
        
        // Update hotness score
        entry.hotness_score = entry.execution_count * 10 + 
                              static_cast<Core::u32>(entry.total_cycles / 1000);
    }

    ExecutionProfiler::ProfileData ExecutionProfiler::GetProfile(Core::Address address) const {
        auto it = profiles_.find(address);
        if (it != profiles_.end()) {
            return it->second;
        }
        
        // Return empty profile
        ProfileData empty;
        empty.execution_count = 0;
        empty.total_cycles = 0;
        empty.hotness_score = 0;
        empty.last_execution = std::chrono::high_resolution_clock::now();
        return empty;
    }

    std::vector<Core::Address> ExecutionProfiler::GetHotSpots(Core::u32 threshold) const {
        std::vector<Core::Address> hot_spots;
        
        for (const auto& [address, profile] : profiles_) {
            if (profile.hotness_score >= threshold) {
                hot_spots.push_back(address);
            }
        }
        
        // Sort by hotness score (descending)
        std::sort(hot_spots.begin(), hot_spots.end(), 
            [this](Core::Address a, Core::Address b) {
                auto it_a = profiles_.find(a);
                auto it_b = profiles_.find(b);
                return it_a->second.hotness_score > it_b->second.hotness_score;
            });
        
        return hot_spots;
    }

    void ExecutionProfiler::Reset() {
        profiles_.clear();
    }

    Core::u32 ExecutionProfiler::GetProfileCount() const {
        return static_cast<Core::u32>(profiles_.size());
    }

} // namespace Emulator::JIT
