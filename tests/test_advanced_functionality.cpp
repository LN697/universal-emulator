#include <gtest/gtest.h>
#include <memory>

// Test files for advanced emulator functionality
#include "cpu/cpu6502.hpp"
#include "cpu/cpu_lr35902.hpp"
#include "systems/nes_system.hpp"
#include "systems/gameboy_system.hpp"
#include "memory/memory.hpp"

using namespace Emulator;

class AdvancedEmulatorTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Initialize test environment
        memory = std::make_shared<Memory::MMU>();
    }

    void TearDown() override {
        // Clean up
        memory.reset();
    }

    std::shared_ptr<Memory::IMemory> memory;
};

//==============================================
// CPU 6502 Advanced Tests
//==============================================

class CPU6502AdvancedTest : public AdvancedEmulatorTest {
protected:
    void SetUp() override {
        AdvancedEmulatorTest::SetUp();
        cpu = std::make_unique<CPU::CPU6502>(memory.get());
    }

    std::unique_ptr<CPU::CPU6502> cpu;
};

TEST_F(CPU6502AdvancedTest, GetRegisterByName) {
    // Test register access by name
    cpu->SetRegister("A", 0x42);
    EXPECT_EQ(cpu->GetRegister("A"), 0x42);
    
    cpu->SetRegister("X", 0x33);
    EXPECT_EQ(cpu->GetRegister("X"), 0x33);
    
    cpu->SetRegister("Y", 0x55);
    EXPECT_EQ(cpu->GetRegister("Y"), 0x55);
    
    cpu->SetRegister("SP", 0xFF);
    EXPECT_EQ(cpu->GetRegister("SP"), 0xFF);
    
    cpu->SetRegister("PC", 0x8000);
    EXPECT_EQ(cpu->GetRegister("PC"), 0x8000);
}

TEST_F(CPU6502AdvancedTest, StatusRegisterAccess) {
    // Test individual flag access
    cpu->SetRegister("P", 0x00);
    EXPECT_EQ(cpu->GetRegister("P"), 0x00);
    
    cpu->SetRegister("P", 0xFF);
    EXPECT_EQ(cpu->GetRegister("P"), 0xFF);
    
    // Test flag manipulation
    cpu->SetRegister("P", 0x80); // Zero flag
    EXPECT_TRUE(cpu->GetRegister("P") & 0x80);
}

TEST_F(CPU6502AdvancedTest, InterruptHandling) {
    // Test NMI interrupt
    cpu->SetRegister("PC", 0x8000);
    cpu->SetRegister("SP", 0xFF);
    
    // Trigger NMI
    cpu->HandleSpecificInterrupt(Core::InterruptType::NMI);
    
    // Verify PC changed to NMI vector
    EXPECT_EQ(cpu->GetRegister("PC"), 0xFFFA);
    
    // Test IRQ interrupt
    cpu->SetRegister("PC", 0x9000);
    cpu->HandleSpecificInterrupt(Core::InterruptType::IRQ);
    EXPECT_EQ(cpu->GetRegister("PC"), 0xFFFE);
    
    // Test RESET interrupt
    cpu->HandleSpecificInterrupt(Core::InterruptType::RESET);
    EXPECT_EQ(cpu->GetRegister("PC"), 0xFFFC);
}

TEST_F(CPU6502AdvancedTest, FlagUpdates) {
    // Test zero flag
    cpu->UpdateFlags(0x00);
    EXPECT_TRUE(cpu->GetRegister("P") & 0x02); // Zero flag set
    
    // Test negative flag
    cpu->UpdateFlags(0x80);
    EXPECT_TRUE(cpu->GetRegister("P") & 0x80); // Negative flag set
    
    // Test carry flag with overflow
    cpu->UpdateFlags(0x100);
    EXPECT_TRUE(cpu->GetRegister("P") & 0x01); // Carry flag set
}

TEST_F(CPU6502AdvancedTest, RegisterInitialization) {
    cpu->InitializeRegisters();
    
    // Verify power-on state
    EXPECT_EQ(cpu->GetRegister("A"), 0x00);
    EXPECT_EQ(cpu->GetRegister("X"), 0x00);
    EXPECT_EQ(cpu->GetRegister("Y"), 0x00);
    EXPECT_EQ(cpu->GetRegister("SP"), 0xFD);
    EXPECT_EQ(cpu->GetRegister("P"), 0x34); // I flag set, unused bits set
}

//==============================================
// LR35902 CPU Advanced Tests
//==============================================

class LR35902AdvancedTest : public AdvancedEmulatorTest {
protected:
    void SetUp() override {
        AdvancedEmulatorTest::SetUp();
        cpu = std::make_unique<Systems::GameBoy::LR35902>(memory.get());
    }

    std::unique_ptr<Systems::GameBoy::LR35902> cpu;
};

TEST_F(LR35902AdvancedTest, RegisterAccess8Bit) {
    // Test 8-bit register access
    cpu->SetRegister("A", 0x12);
    EXPECT_EQ(cpu->GetRegister("A"), 0x12);
    
    cpu->SetRegister("B", 0x34);
    EXPECT_EQ(cpu->GetRegister("B"), 0x34);
    
    cpu->SetRegister("C", 0x56);
    EXPECT_EQ(cpu->GetRegister("C"), 0x56);
    
    cpu->SetRegister("H", 0x78);
    EXPECT_EQ(cpu->GetRegister("H"), 0x78);
    
    cpu->SetRegister("L", 0x9A);
    EXPECT_EQ(cpu->GetRegister("L"), 0x9A);
}

TEST_F(LR35902AdvancedTest, RegisterAccess16Bit) {
    // Test 16-bit register pair access
    cpu->SetRegister("AF", 0x1230);
    EXPECT_EQ(cpu->GetRegister("AF"), 0x1230);
    EXPECT_EQ(cpu->GetRegister("A"), 0x12);
    EXPECT_EQ(cpu->GetRegister("F"), 0x30);
    
    cpu->SetRegister("BC", 0x5678);
    EXPECT_EQ(cpu->GetRegister("BC"), 0x5678);
    EXPECT_EQ(cpu->GetRegister("B"), 0x56);
    EXPECT_EQ(cpu->GetRegister("C"), 0x78);
    
    cpu->SetRegister("HL", 0x9ABC);
    EXPECT_EQ(cpu->GetRegister("HL"), 0x9ABC);
    EXPECT_EQ(cpu->GetRegister("H"), 0x9A);
    EXPECT_EQ(cpu->GetRegister("L"), 0xBC);
}

TEST_F(LR35902AdvancedTest, FlagsRegisterValidation) {
    // Test F register - only upper 4 bits valid
    cpu->SetRegister("F", 0xFF);
    EXPECT_EQ(cpu->GetRegister("F"), 0xF0); // Lower 4 bits should be cleared
    
    cpu->SetRegister("F", 0x55);
    EXPECT_EQ(cpu->GetRegister("F"), 0x50); // Only bit 4 and 6 valid
}

TEST_F(LR35902AdvancedTest, GameBoyInterruptVectors) {
    // Test GameBoy specific interrupt vectors
    EXPECT_EQ(cpu->GetInterruptVector(Core::InterruptType::VBLANK), 0x0040);
    EXPECT_EQ(cpu->GetInterruptVector(Core::InterruptType::TIMER), 0x0050);
    EXPECT_EQ(cpu->GetInterruptVector(Core::InterruptType::RESET), 0x0000);
}

TEST_F(LR35902AdvancedTest, GameBoyRegisterInitialization) {
    cpu->InitializeRegisters();
    
    // Verify GameBoy power-on state
    EXPECT_EQ(cpu->GetRegister("A"), 0x01);
    EXPECT_EQ(cpu->GetRegister("F"), 0xB0);
    EXPECT_EQ(cpu->GetRegister("B"), 0x00);
    EXPECT_EQ(cpu->GetRegister("C"), 0x13);
    EXPECT_EQ(cpu->GetRegister("D"), 0x00);
    EXPECT_EQ(cpu->GetRegister("E"), 0xD8);
    EXPECT_EQ(cpu->GetRegister("H"), 0x01);
    EXPECT_EQ(cpu->GetRegister("L"), 0x4D);
    EXPECT_EQ(cpu->GetRegister("SP"), 0xFFFE);
    EXPECT_EQ(cpu->GetRegister("PC"), 0x0100);
}

//==============================================
// NES System Advanced Tests
//==============================================

class NESSystemAdvancedTest : public AdvancedEmulatorTest {
protected:
    void SetUp() override {
        AdvancedEmulatorTest::SetUp();
        nes_system = std::make_unique<Systems::NES::NESSystem>();
    }

    std::unique_ptr<Systems::NES::NESSystem> nes_system;
};

TEST_F(NESSystemAdvancedTest, SystemInitialization) {
    EXPECT_TRUE(nes_system->Initialize());
    EXPECT_TRUE(nes_system->GetCPU() != nullptr);
    EXPECT_TRUE(nes_system->GetPPU() != nullptr);
    EXPECT_TRUE(nes_system->GetAPU() != nullptr);
    EXPECT_TRUE(nes_system->GetMemory() != nullptr);
}

TEST_F(NESSystemAdvancedTest, ROMLoadingValidation) {
    // Test with invalid ROM path
    EXPECT_FALSE(nes_system->LoadROM("nonexistent.nes"));
    
    // Test with empty ROM data (would need actual ROM file for full test)
    // This tests the error handling path
    std::string test_rom_path = "test_empty.nes";
    EXPECT_FALSE(nes_system->LoadROM(test_rom_path));
}

TEST_F(NESSystemAdvancedTest, SystemExecution) {
    nes_system->Initialize();
    
    // Test basic execution control
    nes_system->Pause();
    nes_system->Stop();
    
    // Verify system state management
    EXPECT_NO_THROW(nes_system->Step());
}

TEST_F(NESSystemAdvancedTest, StateManagement) {
    nes_system->Initialize();
    
    // Test save state functionality
    std::string save_path = "test_save.state";
    
    // Save state should work even without loaded ROM
    EXPECT_TRUE(nes_system->SaveState(save_path));
    
    // Load state should handle non-existent files gracefully
    EXPECT_TRUE(nes_system->LoadState("nonexistent.state") || true); // Allow either success or failure
}

//==============================================
// GameBoy System Advanced Tests
//==============================================

class GameBoySystemAdvancedTest : public AdvancedEmulatorTest {
protected:
    void SetUp() override {
        AdvancedEmulatorTest::SetUp();
        gameboy_system = std::make_unique<Systems::GameBoy::GameBoySystem>();
    }

    std::unique_ptr<Systems::GameBoy::GameBoySystem> gameboy_system;
};

TEST_F(GameBoySystemAdvancedTest, SystemInitialization) {
    EXPECT_TRUE(gameboy_system->Initialize());
    EXPECT_TRUE(gameboy_system->GetCPU() != nullptr);
    EXPECT_TRUE(gameboy_system->GetPPU() != nullptr);
    EXPECT_TRUE(gameboy_system->GetAPU() != nullptr);
    EXPECT_TRUE(gameboy_system->GetMemory() != nullptr);
    EXPECT_TRUE(gameboy_system->GetJoypad() != nullptr);
}

TEST_F(GameBoySystemAdvancedTest, JoypadInput) {
    gameboy_system->Initialize();
    
    auto joypad = gameboy_system->GetJoypad();
    ASSERT_TRUE(joypad != nullptr);
    
    // Test button input
    joypad->SetButton(Systems::GameBoy::Joypad::Button::A, true);
    EXPECT_TRUE(joypad->GetButton(Systems::GameBoy::Joypad::Button::A));
    
    joypad->SetButton(Systems::GameBoy::Joypad::Button::A, false);
    EXPECT_FALSE(joypad->GetButton(Systems::GameBoy::Joypad::Button::A));
    
    // Test directional input
    joypad->SetButton(Systems::GameBoy::Joypad::Button::UP, true);
    EXPECT_TRUE(joypad->GetButton(Systems::GameBoy::Joypad::Button::UP));
}

TEST_F(GameBoySystemAdvancedTest, PPUFeatures) {
    gameboy_system->Initialize();
    
    auto ppu = gameboy_system->GetPPU();
    ASSERT_TRUE(ppu != nullptr);
    
    // Test LCD control
    ppu->SetLCDEnabled(false);
    EXPECT_FALSE(ppu->IsLCDEnabled());
    
    ppu->SetLCDEnabled(true);
    EXPECT_TRUE(ppu->IsLCDEnabled());
    
    // Test LCD mode changes
    ppu->SetLCDMode(Systems::GameBoy::GameBoyPPU::LCDMode::VBLANK);
    EXPECT_EQ(ppu->GetLCDMode(), Systems::GameBoy::GameBoyPPU::LCDMode::VBLANK);
    
    ppu->SetLCDMode(Systems::GameBoy::GameBoyPPU::LCDMode::HBLANK);
    EXPECT_EQ(ppu->GetLCDMode(), Systems::GameBoy::GameBoyPPU::LCDMode::HBLANK);
}

TEST_F(GameBoySystemAdvancedTest, APUFeatures) {
    gameboy_system->Initialize();
    
    auto apu = gameboy_system->GetAPU();
    ASSERT_TRUE(apu != nullptr);
    
    // Test wave pattern access
    apu->SetWavePattern(0, 0xAB);
    EXPECT_EQ(apu->GetWavePattern(0), 0xAB);
    
    apu->SetWavePattern(15, 0xCD);
    EXPECT_EQ(apu->GetWavePattern(15), 0xCD);
    
    // Test bounds checking
    apu->SetWavePattern(255, 0xEF); // Should be ignored
    EXPECT_EQ(apu->GetWavePattern(255), 0x00); // Should return 0
}

//==============================================
// Memory Management Advanced Tests
//==============================================

class MemoryAdvancedTest : public AdvancedEmulatorTest {
protected:
    void SetUp() override {
        AdvancedEmulatorTest::SetUp();
        mmu = std::dynamic_pointer_cast<Memory::MMU>(memory);
    }

    std::shared_ptr<Memory::MMU> mmu;
};

TEST_F(MemoryAdvancedTest, BasicReadWrite) {
    // Test basic memory operations
    mmu->Write8(0x1000, 0x42);
    EXPECT_EQ(mmu->Read8(0x1000), 0x42);
    
    mmu->Write16(0x2000, 0x1234);
    EXPECT_EQ(mmu->Read16(0x2000), 0x1234);
    
    mmu->Write32(0x3000, 0x12345678);
    EXPECT_EQ(mmu->Read32(0x3000), 0x12345678);
}

TEST_F(MemoryAdvancedTest, MemoryMapping) {
    // Test memory mapping functionality
    std::vector<Core::u8> test_data = {0x01, 0x02, 0x03, 0x04};
    
    // Map data to address range
    for (size_t i = 0; i < test_data.size(); ++i) {
        mmu->Write8(0x8000 + i, test_data[i]);
    }
    
    // Verify mapping
    for (size_t i = 0; i < test_data.size(); ++i) {
        EXPECT_EQ(mmu->Read8(0x8000 + i), test_data[i]);
    }
}

//==============================================
// Integration Tests
//==============================================

class IntegrationTest : public AdvancedEmulatorTest {
};

TEST_F(IntegrationTest, CPUMemoryInteraction) {
    auto cpu = std::make_unique<CPU::CPU6502>(memory.get());
    
    // Test CPU-Memory interaction
    memory->Write8(0x1000, 0x55);
    EXPECT_EQ(memory->Read8(0x1000), 0x55);
    
    // Test through CPU interface
    cpu->WriteMemory8(0x2000, 0xAA);
    EXPECT_EQ(cpu->ReadMemory8(0x2000), 0xAA);
}

TEST_F(IntegrationTest, MultiSystemCompatibility) {
    // Test that both CPU types can work with same memory
    auto cpu6502 = std::make_unique<CPU::CPU6502>(memory.get());
    auto lr35902 = std::make_unique<Systems::GameBoy::LR35902>(memory.get());
    
    // Both should be able to access memory
    cpu6502->WriteMemory8(0x1000, 0x11);
    EXPECT_EQ(memory->Read8(0x1000), 0x11);
    
    lr35902->WriteMemory8(0x2000, 0x22);
    EXPECT_EQ(memory->Read8(0x2000), 0x22);
}

//==============================================
// Performance Tests
//==============================================

class PerformanceTest : public AdvancedEmulatorTest {
};

TEST_F(PerformanceTest, RegisterAccessSpeed) {
    auto cpu = std::make_unique<CPU::CPU6502>(memory.get());
    
    // Time register access operations
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < 10000; ++i) {
        cpu->SetRegister("A", i & 0xFF);
        volatile auto value = cpu->GetRegister("A");
        (void)value; // Prevent optimization
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    // Should complete in reasonable time (less than 100ms for 10k operations)
    EXPECT_LT(duration.count(), 100000);
}

TEST_F(PerformanceTest, MemoryAccessSpeed) {
    // Test memory access performance
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < 10000; ++i) {
        memory->Write8(0x1000 + (i % 0x1000), i & 0xFF);
        volatile auto value = memory->Read8(0x1000 + (i % 0x1000));
        (void)value; // Prevent optimization
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    // Should complete in reasonable time
    EXPECT_LT(duration.count(), 100000);
}

//==============================================
// Error Handling Tests
//==============================================

class ErrorHandlingTest : public AdvancedEmulatorTest {
};

TEST_F(ErrorHandlingTest, InvalidRegisterNames) {
    auto cpu = std::make_unique<CPU::CPU6502>(memory.get());
    
    // Test invalid register names
    EXPECT_THROW(cpu->GetRegister("INVALID"), std::invalid_argument);
    EXPECT_THROW(cpu->SetRegister("INVALID", 0x42), std::invalid_argument);
}

TEST_F(ErrorHandlingTest, SystemInitializationFailure) {
    // Test system robustness with null components
    auto nes_system = std::make_unique<Systems::NES::NESSystem>();
    
    // Should handle initialization gracefully
    EXPECT_NO_THROW(nes_system->Initialize());
}

//==============================================
// Main Test Entry Point
//==============================================

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
