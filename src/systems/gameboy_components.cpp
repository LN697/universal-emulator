#include "systems/gameboy_system.hpp"
#include "cpu/cpu_lr35902.hpp"

namespace Emulator::Systems::GameBoy {

    //==============================================
    // LR35902 CPU Implementation
    //==============================================
    
    LR35902::LR35902(Memory::IMemory* memory) 
        : GenericCPU("LR35902", memory, nullptr) {
        // Initialize LR35902-specific functionality
        InitializeRegisters();
    }

    // LR35902 virtual function implementations
    Core::u32 LR35902::GetRegister(const std::string& name) const {
        // Implement register access by name for GameBoy LR35902 CPU
        if (name == "A") return GetA();
        if (name == "F") return GetF();
        if (name == "B") return GetB();
        if (name == "C") return GetC();
        if (name == "D") return GetD();
        if (name == "E") return GetE();
        if (name == "H") return GetH();
        if (name == "L") return GetL();
        
        // 16-bit register pairs
        if (name == "AF") return GetAF();
        if (name == "BC") return GetBC();
        if (name == "DE") return GetDE();
        if (name == "HL") return GetHL();
        if (name == "SP") return GetSP();
        if (name == "PC") return pc_;
        
        throw std::invalid_argument("Unknown register name: " + name);
    }

    void LR35902::SetRegister(const std::string& name, Core::u32 value) {
        // Implement register setting by name for GameBoy LR35902 CPU
        if (name == "A") {
            SetA(static_cast<Core::u8>(value & 0xFF));
        } else if (name == "F") {
            SetF(static_cast<Core::u8>(value & 0xF0)); // Only upper 4 bits valid for flags
        } else if (name == "B") {
            SetB(static_cast<Core::u8>(value & 0xFF));
        } else if (name == "C") {
            SetC(static_cast<Core::u8>(value & 0xFF));
        } else if (name == "D") {
            SetD(static_cast<Core::u8>(value & 0xFF));
        } else if (name == "E") {
            SetE(static_cast<Core::u8>(value & 0xFF));
        } else if (name == "H") {
            SetH(static_cast<Core::u8>(value & 0xFF));
        } else if (name == "L") {
            SetL(static_cast<Core::u8>(value & 0xFF));
        } else if (name == "AF") {
            SetAF(static_cast<Core::u16>(value & 0xFFF0));
        } else if (name == "BC") {
            SetBC(static_cast<Core::u16>(value & 0xFFFF));
        } else if (name == "DE") {
            SetDE(static_cast<Core::u16>(value & 0xFFFF));
        } else if (name == "HL") {
            SetHL(static_cast<Core::u16>(value & 0xFFFF));
        } else if (name == "SP") {
            SetSP(static_cast<Core::u16>(value & 0xFFFF));
        } else if (name == "PC") {
            pc_ = static_cast<Core::Address>(value);
        } else {
            throw std::invalid_argument("Unknown register name: " + name);
        }
    }

    void LR35902::HandleSpecificInterrupt(Core::InterruptType type) {
        // GameBoy specific interrupt handling - push PC and jump to vector
        
        // Disable interrupts
        SetIME(false);
        
        // Push current PC to stack
        Push16(static_cast<Core::u16>(pc_));
        
        // Jump to interrupt vector
        pc_ = GetInterruptVector(type);
        
        // Takes 5 machine cycles - this would be handled by the instruction decoder
    }

    Core::Address LR35902::GetInterruptVector(Core::InterruptType type) const {
        switch (type) {
            case Core::InterruptType::VBLANK:  return 0x0040; // V-Blank
            case Core::InterruptType::TIMER:   return 0x0050; // Timer
            case Core::InterruptType::NMI:     return 0x0048; // LCD Status (treated as NMI equivalent)
            case Core::InterruptType::IRQ:     return 0x0058; // Serial Transfer (treated as IRQ equivalent)
            case Core::InterruptType::RESET:   return 0x0000; // Reset vector
            default: return 0x0000;
        }
    }

    void LR35902::UpdateFlags(Core::u16 result) {
        // GameBoy LR35902 flag handling
        Core::u8 flags = GetF() & 0x0F; // Preserve lower nibble
        
        // Zero flag
        if ((result & 0xFF) == 0) {
            flags |= 0x80;
        } else {
            flags &= static_cast<Core::u8>(~0x80);
        }
        
        // Half carry flag (bit 4)
        if ((result & 0x10) != 0) {
            flags |= 0x20;
        } else {
            flags &= static_cast<Core::u8>(~0x20);
        }
        
        // Carry flag (bit 8)
        if ((result & 0x100) != 0) {
            flags |= 0x10;
        } else {
            flags &= static_cast<Core::u8>(~0x10);
        }
        
        SetF(flags);
    }

    void LR35902::InitializeRegisters() {
        // GameBoy power-on register state
        SetA(0x01);           // A register
        SetF(0xB0);           // F register (flags)
        SetB(0x00);           // B register
        SetC(0x13);           // C register
        SetD(0x00);           // D register
        SetE(0xD8);           // E register
        SetH(0x01);           // H register
        SetL(0x4D);           // L register
        
        SetSP(0xFFFE);        // Stack pointer
        pc_ = 0x0100;         // Program counter (start of cartridge)
        
        SetIME(false);
    }

    //==============================================
    // GameBoy PPU Implementation  
    //==============================================
    
    GameBoyPPU::GameBoyPPU()
        : GenericPPU("GameBoy PPU", GB_SCREEN_WIDTH, GB_SCREEN_HEIGHT, GB_VRAM_SIZE),
          lcd_enabled_(true) {
        
        // Initialize palette data
        dmg_bg_palette_.fill(0);
        dmg_obj_palette_0_.fill(0);
        dmg_obj_palette_1_.fill(0);
        
        // Set default palette
        dmg_bg_palette_ = {0, 1, 2, 3}; // Background palette
    }

    void GameBoyPPU::SetLCDEnabled(bool enabled) {
        lcd_enabled_ = enabled;
        
        if (!enabled) {
            // Reset LCD state when disabled
            SetLCDMode(LCDMode::VBLANK);
        } else {
            // Start LCD
            SetLCDMode(LCDMode::OAM_SEARCH);
        }
    }

    bool GameBoyPPU::IsLCDEnabled() const {
        return lcd_enabled_;
    }

    void GameBoyPPU::SetLCDMode(LCDMode mode) {
        lcd_mode_ = mode;
        
        // Update LCD status register
        Core::u8 status = ReadRegister(0xFF41) & 0xFC; // Clear mode bits
        switch (mode) {
            case LCDMode::HBLANK:
                status |= 0x00;
                break;
            case LCDMode::VBLANK:
                status |= 0x01;
                break;
            case LCDMode::OAM_SEARCH:
                status |= 0x02;
                break;
            case LCDMode::PIXEL_TRANSFER:
                status |= 0x03;
                break;
        }
        WriteRegister(0xFF41, status);
    }

    GameBoyPPU::LCDMode GameBoyPPU::GetLCDMode() const {
        return lcd_mode_;
    }

    void GameBoyPPU::SetDMGPalette(Core::u8 palette_data, bool is_sprite, Core::u8 palette_id) {
        if (is_sprite) {
            if (palette_id == 0) {
                // Sprite palette 0 (OBP0)
                dmg_obj_palette_0_[0] = palette_data & 0x03;
                dmg_obj_palette_0_[1] = (palette_data >> 2) & 0x03;
                dmg_obj_palette_0_[2] = (palette_data >> 4) & 0x03;
                dmg_obj_palette_0_[3] = (palette_data >> 6) & 0x03;
            } else if (palette_id == 1) {
                // Sprite palette 1 (OBP1)
                dmg_obj_palette_1_[0] = palette_data & 0x03;
                dmg_obj_palette_1_[1] = (palette_data >> 2) & 0x03;
                dmg_obj_palette_1_[2] = (palette_data >> 4) & 0x03;
                dmg_obj_palette_1_[3] = (palette_data >> 6) & 0x03;
            }
        } else {
            // Background palette (BGP)
            dmg_bg_palette_[0] = palette_data & 0x03;
            dmg_bg_palette_[1] = (palette_data >> 2) & 0x03;
            dmg_bg_palette_[2] = (palette_data >> 4) & 0x03;
            dmg_bg_palette_[3] = (palette_data >> 6) & 0x03;
        }
    }

    Core::u8 GameBoyPPU::ReadRegister(Core::Address address) {
        switch (address) {
            case 0xFF40: // LCDC - LCD Control
                return lcd_enabled_ ? 0x91 : 0x11;
                
            case 0xFF41: // STAT - LCD Status
                {
                    Core::u8 status = 0x80; // Bit 7 always set
                    status |= static_cast<Core::u8>(lcd_mode_);
                    return status;
                }
                
            case 0xFF44: // LY - LCD Y-Coordinate
                return 0; // Simplified - always return 0
                
            case 0xFF47: // BGP - Background Palette Data
                {
                    return static_cast<Core::u8>(dmg_bg_palette_[0] | (dmg_bg_palette_[1] << 2) | 
                                                 (dmg_bg_palette_[2] << 4) | (dmg_bg_palette_[3] << 6));
                }
                
            case 0xFF48: // OBP0 - Object Palette 0 Data
                {
                    return static_cast<Core::u8>(dmg_obj_palette_0_[0] | (dmg_obj_palette_0_[1] << 2) | 
                                                 (dmg_obj_palette_0_[2] << 4) | (dmg_obj_palette_0_[3] << 6));
                }
                
            case 0xFF49: // OBP1 - Object Palette 1 Data
                {
                    return static_cast<Core::u8>(dmg_obj_palette_1_[0] | (dmg_obj_palette_1_[1] << 2) | 
                                                 (dmg_obj_palette_1_[2] << 4) | (dmg_obj_palette_1_[3] << 6));
                }
                
            default:
                return 0xFF; // Default return for unmapped registers
        }
    }

    void GameBoyPPU::WriteRegister(Core::Address address, Core::u8 value) {
        switch (address) {
            case 0xFF40: // LCDC - LCD Control
                {
                    bool was_enabled = IsLCDEnabled();
                    lcd_enabled_ = (value & 0x80) != 0;
                    bool now_enabled = IsLCDEnabled();
                    
                    if (was_enabled != now_enabled) {
                        SetLCDEnabled(now_enabled);
                    }
                }
                break;
                
            case 0xFF47: // BGP - Background Palette Data
                SetDMGPalette(value, false, 0);
                break;
                
            case 0xFF48: // OBP0 - Object Palette 0 Data
                SetDMGPalette(value, true, 0);
                break;
                
            case 0xFF49: // OBP1 - Object Palette 1 Data
                SetDMGPalette(value, true, 1);
                break;
                
            default:
                // Ignore writes to unmapped registers
                break;
        }
    }

    void GameBoyPPU::UpdateTimings() {
        if (!IsLCDEnabled()) {
            return;
        }
        
        // Simplified timing - just call base class
        GenericPPU::UpdateTimings();
    }

    void GameBoyPPU::ProcessScanline() {
        // Simplified scanline processing - just call base class
        GenericPPU::ProcessScanline();
    }

    PPU::Color GameBoyPPU::ConvertDMGColor(Core::u8 color_id, const std::array<Core::u8, 4>& palette) const {
        // Convert 2-bit GameBoy color to RGB
        Core::u8 shade = palette[color_id & 0x03];
        
        switch (shade) {
            case 0: return {255, 255, 255, 255}; // White
            case 1: return {192, 192, 192, 255}; // Light gray
            case 2: return {96, 96, 96, 255};    // Dark gray
            case 3: return {0, 0, 0, 255};       // Black
            default: return {0, 0, 0, 255};
        }
    }

    //==============================================
    // GameBoy APU Implementation
    //==============================================
    
    GameBoyAPU::GameBoyAPU()
        : GenericAPU("GameBoy APU") {
        
        // Initialize wave pattern RAM
        wave_pattern_ram_.fill(0);
    }

    void GameBoyAPU::SetWavePattern(Core::u8 index, Core::u8 data) {
        if (index < wave_pattern_ram_.size()) {
            wave_pattern_ram_[index] = data;
        }
    }

    Core::u8 GameBoyAPU::GetWavePattern(Core::u8 index) const {
        if (index < wave_pattern_ram_.size()) {
            return wave_pattern_ram_[index];
        }
        return 0;
    }

    //==============================================
    // Joypad Implementation
    //==============================================
    
    Joypad::Joypad() : Core::Component("Joypad") {
        // Initialize button states
        buttons_.fill(false); // All buttons released
        joyp_register_ = 0xFF;
        joypad_callback_ = nullptr;
    }

    bool Joypad::Initialize() {
        return Component::Initialize();
    }

    void Joypad::Reset() {
        Component::Reset();
        buttons_.fill(false);
        joyp_register_ = 0xFF;
    }

    void Joypad::Shutdown() {
        Component::Shutdown();
    }

    Core::CycleCount Joypad::Step(Core::CycleCount cycles [[maybe_unused]]) {
        // Joypad doesn't need regular stepping
        return cycles;
    }

    bool Joypad::SaveState(std::vector<Core::u8>& state [[maybe_unused]]) const {
        // Save joypad state
        return true;
    }

    bool Joypad::LoadState(const std::vector<Core::u8>& state [[maybe_unused]]) {
        // Load joypad state
        return true;
    }

    size_t Joypad::GetStateSize() const {
        return sizeof(buttons_) + sizeof(joyp_register_);
    }

    void Joypad::SetButton(Button button, bool pressed) {
        size_t index = static_cast<size_t>(button);
        if (index < buttons_.size()) {
            bool was_pressed = buttons_[index];
            buttons_[index] = pressed;
            
            // Trigger interrupt on button press
            if (pressed && !was_pressed && joypad_callback_) {
                joypad_callback_();
            }
        }
    }

    bool Joypad::GetButton(Button button) const {
        size_t index = static_cast<size_t>(button);
        if (index < buttons_.size()) {
            return buttons_[index];
        }
        return false;
    }

    Core::u8 Joypad::ReadJOYP() const {
        // JOYP register format:
        // Bit 7: Not used
        // Bit 6: Not used
        // Bit 5: P15 Select Action buttons (0=Select)
        // Bit 4: P14 Select Direction buttons (0=Select)
        // Bit 3: P13 Down/Start (0=Pressed)
        // Bit 2: P12 Up/Select (0=Pressed)
        // Bit 1: P11 Left/B (0=Pressed)
        // Bit 0: P10 Right/A (0=Pressed)
        
        Core::u8 result = joyp_register_ & 0xF0; // Get selection bits
        
        bool select_directions = !(joyp_register_ & 0x10);
        bool select_actions = !(joyp_register_ & 0x20);
        
        if (select_directions) {
            if (!GetButton(Button::DOWN))  result |= 0x08;
            if (!GetButton(Button::UP))    result |= 0x04;
            if (!GetButton(Button::LEFT))  result |= 0x02;
            if (!GetButton(Button::RIGHT)) result |= 0x01;
        } else if (select_actions) {
            if (!GetButton(Button::START))  result |= 0x08;
            if (!GetButton(Button::SELECT)) result |= 0x04;
            if (!GetButton(Button::B))      result |= 0x02;
            if (!GetButton(Button::A))      result |= 0x01;
        } else {
            result |= 0x0F; // No buttons selected
        }
        
        return result;
    }

    void Joypad::WriteJOYP(Core::u8 value) {
        // Only bits 5 and 4 are writable
        joyp_register_ = (joyp_register_ & 0x0F) | (value & 0x30);
    }

} // namespace Emulator::Systems::GameBoy
