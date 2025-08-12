#pragma once

#include <cstdint>
#include <memory>
#include <functional>
#include <chrono>

namespace Emulator::Core {
    // Basic type definitions
    using u8 = std::uint8_t;
    using u16 = std::uint16_t;
    using u32 = std::uint32_t;
    using u64 = std::uint64_t;
    
    using s8 = std::int8_t;
    using s16 = std::int16_t;
    using s32 = std::int32_t;
    using s64 = std::int64_t;
    
    using f32 = float;
    using f64 = double;
    
    // System cycle count type
    using CycleCount = u64;
    using Timestamp = std::chrono::high_resolution_clock::time_point;
    
    // Memory address types
    using Address = u32;
    using PhysicalAddress = u32;
    using VirtualAddress = u32;
    
    // Register types
    using Register8 = u8;
    using Register16 = u16;
    using Register32 = u32;
    
    // Interrupt types
    enum class InterruptType : u8 {
        NONE = 0x00,
        NMI = 0x01,
        IRQ = 0x02,
        RESET = 0x04,
        DMA = 0x08,
        VBLANK = 0x10,
        HBLANK = 0x20,
        TIMER = 0x40,
        JOYPAD = 0x80
    };
    
    // System states
    enum class SystemState : u8 {
        STOPPED,
        RUNNING,
        PAUSED,
        DEBUGGING,
        ERROR
    };
    
    // CPU execution modes
    enum class ExecutionMode : u8 {
        INTERPRETED,
        JIT_COMPILED,
        CACHED_INTERPRETED,
        DYNAMIC_RECOMPILED
    };
    
    // Memory access types
    enum class MemoryAccessType : u8 {
        READ,
        WRITE,
        EXECUTE,
        DMA_READ,
        DMA_WRITE
    };
    
    // Constants
    constexpr u32 KILOBYTE = 1024;
    constexpr u32 MEGABYTE = 1024 * KILOBYTE;
    constexpr u32 DEFAULT_CACHE_SIZE = 64 * KILOBYTE;
    constexpr u32 MAX_INSTRUCTION_LENGTH = 4; // bytes
    
    // Function pointers
    using InstructionHandler = std::function<void()>;
    using MemoryAccessCallback = std::function<void(Address, u8, MemoryAccessType)>;
    using InterruptCallback = std::function<void(InterruptType)>;
}
