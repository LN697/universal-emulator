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
        if (name == "A") return registers_.a;
        if (name == "F") return registers_.f;
        if (name == "B") return registers_.b;
        if (name == "C") return registers_.c;
        if (name == "D") return registers_.d;
        if (name == "E") return registers_.e;
        if (name == "H") return registers_.h;
        if (name == "L") return registers_.l;
        
        // 16-bit register pairs
        if (name == "AF") return (registers_.a << 8) | registers_.f;
        if (name == "BC") return (registers_.b << 8) | registers_.c;
        if (name == "DE") return (registers_.d << 8) | registers_.e;
        if (name == "HL") return (registers_.h << 8) | registers_.l;
        if (name == "SP") return sp_;
        if (name == "PC") return pc_;
        
        throw std::invalid_argument("Unknown register name: " + name);
    }

    void LR35902::SetRegister(const std::string& name, Core::u32 value) {
        // Implement register setting by name for GameBoy LR35902 CPU
        if (name == "A") {
            registers_.a = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "F") {
            registers_.f = static_cast<Core::u8>(value & 0xF0); // Only upper 4 bits valid for flags
        } else if (name == "B") {
            registers_.b = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "C") {
            registers_.c = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "D") {
            registers_.d = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "E") {
            registers_.e = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "H") {
            registers_.h = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "L") {
            registers_.l = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "AF") {
            registers_.a = static_cast<Core::u8>((value >> 8) & 0xFF);
            registers_.f = static_cast<Core::u8>(value & 0xF0);
        } else if (name == "BC") {
            registers_.b = static_cast<Core::u8>((value >> 8) & 0xFF);
            registers_.c = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "DE") {
            registers_.d = static_cast<Core::u8>((value >> 8) & 0xFF);
            registers_.e = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "HL") {
            registers_.h = static_cast<Core::u8>((value >> 8) & 0xFF);
            registers_.l = static_cast<Core::u8>(value & 0xFF);
        } else if (name == "SP") {
            sp_ = static_cast<Core::u16>(value & 0xFFFF);
        } else if (name == "PC") {
            pc_ = static_cast<Core::Address>(value);
        } else {
            throw std::invalid_argument("Unknown register name: " + name);
        }
    }

    void LR35902::HandleSpecificInterrupt(Core::InterruptType type) {
        // GameBoy specific interrupt handling - push PC and jump to vector
        
        // Disable interrupts
        interrupt_enabled_ = false;
        
        // Push current PC to stack
        Push16(static_cast<Core::u16>(pc_));
        
        // Jump to interrupt vector
        pc_ = GetInterruptVector(type);
        
        // Takes 5 machine cycles
        cycles_ += 20; // 5 * 4 cycles per machine cycle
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
        Core::u8 flags = registers_.f & 0x0F; // Preserve lower nibble
        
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
        
        registers_.f = flags;
    }

    void LR35902::InitializeRegisters() {
        // GameBoy power-on register state
        registers_.a = 0x01;           // A register
        registers_.f = 0xB0;           // F register (flags)
        registers_.b = 0x00;           // B register
        registers_.c = 0x13;           // C register
        registers_.d = 0x00;           // D register
        registers_.e = 0xD8;           // E register
        registers_.h = 0x01;           // H register
        registers_.l = 0x4D;           // L register
        
        sp_ = 0xFFFE;                  // Stack pointer
        pc_ = 0x0100;                  // Program counter (start of cartridge)
        
        interrupt_enabled_ = false;
        cycles_ = 0;
    }

    //==============================================
    // GameBoy PPU Implementation  
    //==============================================
    
    GameBoyPPU::GameBoyPPU()
        : GenericPPU("GameBoy PPU"),
          lcd_enabled_(true),
          lcd_control_register_(0x91),
          current_scanline_(0),
          scanline_cycles_(0),
          frame_complete_(false),
          window_y_(0),
          vblank_callback_(nullptr) {
        
        // Initialize palette data
        for (auto& palette : dmg_palettes_) {
            palette.fill(0);
        }
        
        // Set default palette
        dmg_palettes_[0] = {0, 1, 2, 3}; // Background palette
    }

    void GameBoyPPU::SetLCDEnabled(bool enabled) {
        lcd_enabled_ = enabled;
        
        if (!enabled) {
            lcd_control_register_ &= static_cast<Core::u8>(~0x80);
            // Reset LCD state
            current_scanline_ = 0;
            scanline_cycles_ = 0;
            SetLCDMode(LCDMode::VBLANK);
        } else {
            lcd_control_register_ |= 0x80;
            // Start LCD
            SetLCDMode(LCDMode::OAM_SEARCH);
        }
    }

    bool GameBoyPPU::IsLCDEnabled() const {
        return lcd_enabled_ && (lcd_control_register_ & 0x80);
    }

    void GameBoyPPU::SetLCDMode(LCDMode mode) {
        current_mode_ = mode;
        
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
        
        // Check for STAT interrupts
        if ((status & 0x40) && mode == LCDMode::OAM_SEARCH) {
            // OAM interrupt enabled
            TriggerInterrupt(Core::InterruptType::NMI);
        }
        if ((status & 0x20) && mode == LCDMode::VBLANK) {
            // V-Blank interrupt enabled
            TriggerInterrupt(Core::InterruptType::VBLANK);
        }
        if ((status & 0x10) && mode == LCDMode::HBLANK) {
            // H-Blank interrupt enabled
            TriggerInterrupt(Core::InterruptType::NMI);
        }
    }

    GameBoyPPU::LCDMode GameBoyPPU::GetLCDMode() const {
        return current_mode_;
    }

    void GameBoyPPU::SetDMGPalette(Core::u8 palette_data, bool is_sprite, Core::u8 palette_id) {
        if (is_sprite && palette_id < 2) {
            // Sprite palettes (OBP0, OBP1)
            auto& palette = dmg_palettes_[palette_id + 1];
            palette[0] = palette_data & 0x03;
            palette[1] = (palette_data >> 2) & 0x03;
            palette[2] = (palette_data >> 4) & 0x03;
            palette[3] = (palette_data >> 6) & 0x03;
        } else if (!is_sprite && palette_id == 0) {
            // Background palette (BGP)
            auto& palette = dmg_palettes_[0];
            palette[0] = palette_data & 0x03;
            palette[1] = (palette_data >> 2) & 0x03;
            palette[2] = (palette_data >> 4) & 0x03;
            palette[3] = (palette_data >> 6) & 0x03;
        }
    }

    Core::u8 GameBoyPPU::ReadRegister(Core::Address address) {
        switch (address) {
            case 0xFF40: // LCDC - LCD Control
                return lcd_control_register_;
                
            case 0xFF41: // STAT - LCD Status
                {
                    Core::u8 status = 0x80; // Bit 7 always set
                    status |= static_cast<Core::u8>(current_mode_);
                    // LYC=LY coincidence flag would be checked here
                    return status;
                }
                
            case 0xFF42: // SCY - Scroll Y
                return scroll_y_;
                
            case 0xFF43: // SCX - Scroll X  
                return scroll_x_;
                
            case 0xFF44: // LY - LCD Y-Coordinate
                return static_cast<Core::u8>(current_scanline_);
                
            case 0xFF45: // LYC - LY Compare
                return ly_compare_;
                
            case 0xFF47: // BGP - Background Palette Data
                {
                    const auto& palette = dmg_palettes_[0];
                    return static_cast<Core::u8>(palette[0] | (palette[1] << 2) | (palette[2] << 4) | (palette[3] << 6));
                }
                
            case 0xFF48: // OBP0 - Object Palette 0 Data
                {
                    const auto& palette = dmg_palettes_[1];
                    return static_cast<Core::u8>(palette[0] | (palette[1] << 2) | (palette[2] << 4) | (palette[3] << 6));
                }
                
            case 0xFF49: // OBP1 - Object Palette 1 Data
                {
                    const auto& palette = dmg_palettes_[2];
                    return static_cast<Core::u8>(palette[0] | (palette[1] << 2) | (palette[2] << 4) | (palette[3] << 6));
                }
                
            case 0xFF4A: // WY - Window Y Position
                return window_y_;
                
            case 0xFF4B: // WX - Window X Position
                return window_x_;
                
            default:
                return 0xFF; // Default return for unmapped registers
        }
    }

    void GameBoyPPU::WriteRegister(Core::Address address, Core::u8 value) {
        switch (address) {
            case 0xFF40: // LCDC - LCD Control
                {
                    bool was_enabled = IsLCDEnabled();
                    lcd_control_register_ = value;
                    bool now_enabled = IsLCDEnabled();
                    
                    if (was_enabled != now_enabled) {
                        SetLCDEnabled(now_enabled);
                    }
                }
                break;
                
            case 0xFF41: // STAT - LCD Status (some bits read-only)
                // Only bits 6-3 are writable (interrupt enables)
                {
                    Core::u8 current = ReadRegister(address);
                    current = (current & 0x87) | (value & 0x78);
                    // Would store this in a register if we had one
                }
                break;
                
            case 0xFF42: // SCY - Scroll Y
                scroll_y_ = value;
                break;
                
            case 0xFF43: // SCX - Scroll X
                scroll_x_ = value;
                break;
                
            case 0xFF44: // LY - LCD Y-Coordinate (read-only)
                // Cannot write to LY
                break;
                
            case 0xFF45: // LYC - LY Compare
                ly_compare_ = value;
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
                
            case 0xFF4A: // WY - Window Y Position
                window_y_ = value;
                break;
                
            case 0xFF4B: // WX - Window X Position
                window_x_ = value;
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
        
        // GameBoy LCD timing: 456 cycles per scanline
        static constexpr int GB_CYCLES_PER_SCANLINE = 456;
        static constexpr int GB_SCANLINES_PER_FRAME = 154;
        
        scanline_cycles_ += 1;
        
        if (scanline_cycles_ >= GB_CYCLES_PER_SCANLINE) {
            scanline_cycles_ = 0;
            current_scanline_++;
            
            // Handle frame completion
            if (current_scanline_ >= GB_SCANLINES_PER_FRAME) {
                current_scanline_ = 0;
                frame_complete_ = true;
            }
            
            // Update LCD mode based on scanline
            if (current_scanline_ < 144) {
                // Visible scanlines
                if (scanline_cycles_ < 80) {
                    SetLCDMode(LCDMode::OAM_SEARCH);
                } else if (scanline_cycles_ < 252) {
                    SetLCDMode(LCDMode::PIXEL_TRANSFER);
                } else {
                    SetLCDMode(LCDMode::HBLANK);
                }
            } else {
                // V-Blank period
                if (current_scanline_ == 144 && vblank_callback_) {
                    vblank_callback_();
                }
                SetLCDMode(LCDMode::VBLANK);
            }
        }
        
        GenericPPU::UpdateTimings();
    }

    void GameBoyPPU::ProcessScanline() {
        // Only process visible scanlines when LCD is enabled
        if (!IsLCDEnabled() || current_scanline_ >= 144) {
            return;
        }
        
        // Render background if enabled
        if (lcd_control_register_ & 0x01) {
            RenderBackgroundLine(current_scanline_);
        }
        
        // Render window if enabled and visible
        if ((lcd_control_register_ & 0x20) && current_scanline_ >= window_y_) {
            RenderWindowLine(current_scanline_);
        }
        
        // Render sprites if enabled
        if (lcd_control_register_ & 0x02) {
            RenderSpriteLine(current_scanline_);
        }
        
        GenericPPU::ProcessScanline();
    }

    void GameBoyPPU::RenderBackgroundLine(Core::u16 line) {
        // Background rendering implementation
        Core::u16 map_base = (lcd_control_register_ & 0x08) ? 0x9C00 : 0x9800;
        Core::u16 tile_base = (lcd_control_register_ & 0x10) ? 0x8000 : 0x8800;
        
        Core::u8 y = static_cast<Core::u8>((line + scroll_y_) & 0xFF);
        Core::u8 tile_y = y / 8;
        Core::u8 pixel_y = y % 8;
        
        for (int x = 0; x < 160; x++) {
            Core::u8 pixel_x = static_cast<Core::u8>((x + scroll_x_) & 0xFF);
            Core::u8 tile_x = pixel_x / 8;
            Core::u8 sub_x = pixel_x % 8;
            
            // Get tile index from tilemap
            Core::u16 map_addr = map_base + (tile_y * 32) + tile_x;
            Core::u8 tile_id = 0; // Would read from VRAM
            
            // Get tile data
            Core::u16 tile_addr;
            if (tile_base == 0x8000) {
                tile_addr = tile_base + (tile_id * 16);
            } else {
                // Signed tile addressing
                tile_addr = tile_base + (static_cast<Core::i8>(tile_id) * 16);
            }
            
            // Get pixel color from tile data
            Core::u8 color_id = 0; // Would extract from tile data
            PPU::Color color = ConvertDMGColor(color_id, dmg_palettes_[0]);
            
            // Set pixel in framebuffer
            SetPixel(x, line, color);
        }
    }

    void GameBoyPPU::RenderWindowLine(Core::u16 line) {
        // Window rendering implementation
        if (line < window_y_) {
            return;
        }
        
        Core::u16 map_base = (lcd_control_register_ & 0x40) ? 0x9C00 : 0x9800;
        Core::u16 tile_base = (lcd_control_register_ & 0x10) ? 0x8000 : 0x8800;
        
        Core::u8 window_line = static_cast<Core::u8>(line - window_y_);
        Core::u8 tile_y = window_line / 8;
        Core::u8 pixel_y = window_line % 8;
        
        for (int x = window_x_ - 7; x < 160; x++) {
            if (x < 0) continue;
            
            Core::u8 window_x = static_cast<Core::u8>(x - (window_x_ - 7));
            Core::u8 tile_x = window_x / 8;
            Core::u8 sub_x = window_x % 8;
            
            // Get tile index and render similar to background
            Core::u16 map_addr = map_base + (tile_y * 32) + tile_x;
            Core::u8 tile_id = 0; // Would read from VRAM
            
            Core::u8 color_id = 0; // Would extract from tile data
            PPU::Color color = ConvertDMGColor(color_id, dmg_palettes_[0]);
            
            SetPixel(x, line, color);
        }
    }

    void GameBoyPPU::RenderSpriteLine(Core::u16 line) {
        // Sprite rendering implementation
        Core::u8 sprite_height = (lcd_control_register_ & 0x04) ? 16 : 8;
        
        // Check all 40 sprites in OAM
        for (int sprite = 0; sprite < 40; sprite++) {
            Core::u16 oam_addr = 0xFE00 + (sprite * 4);
            
            // Read sprite attributes (would read from OAM)
            Core::u8 sprite_y = 0;     // oam[0] - 16
            Core::u8 sprite_x = 0;     // oam[1] - 8
            Core::u8 tile_id = 0;      // oam[2]
            Core::u8 attributes = 0;   // oam[3]
            
            // Check if sprite is visible on this line
            if (line < sprite_y || line >= sprite_y + sprite_height) {
                continue;
            }
            
            // Render sprite pixels
            Core::u8 sprite_line = static_cast<Core::u8>(line - sprite_y);
            if (attributes & 0x40) { // Y flip
                sprite_line = static_cast<Core::u8>(sprite_height - 1 - sprite_line);
            }
            
            for (int x = 0; x < 8; x++) {
                int pixel_x = sprite_x + x;
                if (pixel_x < 0 || pixel_x >= 160) continue;
                
                Core::u8 sub_x = static_cast<Core::u8>(x);
                if (attributes & 0x20) { // X flip
                    sub_x = static_cast<Core::u8>(7 - x);
                }
                
                // Get pixel color from sprite tile data
                Core::u8 color_id = 0; // Would extract from tile data
                if (color_id == 0) continue; // Transparent pixel
                
                // Select palette
                Core::u8 palette_id = (attributes & 0x10) ? 2 : 1;
                PPU::Color color = ConvertDMGColor(color_id, dmg_palettes_[palette_id]);
                
                // Check priority and set pixel
                if (!(attributes & 0x80)) { // Sprite above background
                    SetPixel(pixel_x, line, color);
                }
            }
        }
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
        : GenericAPU("GameBoy APU"),
          channel1_enabled_(false),
          channel2_enabled_(false),
          channel3_enabled_(false),
          channel4_enabled_(false),
          master_volume_(0),
          output_enabled_(false) {
        
        // Initialize wave pattern RAM
        wave_pattern_.fill(0);
    }

    void GameBoyAPU::SetWavePattern(Core::u8 index, Core::u8 data) {
        if (index < wave_pattern_.size()) {
            wave_pattern_[index] = data;
        }
    }

    Core::u8 GameBoyAPU::GetWavePattern(Core::u8 index) const {
        if (index < wave_pattern_.size()) {
            return wave_pattern_[index];
        }
        return 0;
    }

    //==============================================
    // Joypad Implementation
    //==============================================
    
    Joypad::Joypad() : Core::Component("Joypad") {
        // Initialize button states
        button_matrix_[0] = 0x0F; // Direction buttons (all released)
        button_matrix_[1] = 0x0F; // Action buttons (all released)
        
        select_directions_ = false;
        select_actions_ = false;
        interrupt_callback_ = nullptr;
    }

    bool Joypad::Initialize() {
        return Component::Initialize();
    }

    void Joypad::Reset() {
        Component::Reset();
        button_matrix_[0] = 0x0F;
        button_matrix_[1] = 0x0F;
        select_directions_ = false;
        select_actions_ = false;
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
        return sizeof(button_matrix_) + sizeof(select_directions_) + sizeof(select_actions_);
    }

    void Joypad::SetButton(Button button, bool pressed) {
        Core::u8 bit_mask = 0;
        Core::u8* matrix_row = nullptr;
        
        switch (button) {
            case Button::RIGHT:
                bit_mask = 0x01;
                matrix_row = &button_matrix_[0];
                break;
            case Button::LEFT:
                bit_mask = 0x02;
                matrix_row = &button_matrix_[0];
                break;
            case Button::UP:
                bit_mask = 0x04;
                matrix_row = &button_matrix_[0];
                break;
            case Button::DOWN:
                bit_mask = 0x08;
                matrix_row = &button_matrix_[0];
                break;
            case Button::A:
                bit_mask = 0x01;
                matrix_row = &button_matrix_[1];
                break;
            case Button::B:
                bit_mask = 0x02;
                matrix_row = &button_matrix_[1];
                break;
            case Button::SELECT:
                bit_mask = 0x04;
                matrix_row = &button_matrix_[1];
                break;
            case Button::START:
                bit_mask = 0x08;
                matrix_row = &button_matrix_[1];
                break;
        }
        
        if (matrix_row) {
            if (pressed) {
                *matrix_row &= static_cast<Core::u8>(~bit_mask); // Clear bit (pressed = 0)
                // Trigger joypad interrupt on button press
                if (interrupt_callback_) {
                    interrupt_callback_();
                }
            } else {
                *matrix_row |= bit_mask; // Set bit (released = 1)
            }
        }
    }

    bool Joypad::GetButton(Button button) const {
        switch (button) {
            case Button::RIGHT:  return !(button_matrix_[0] & 0x01);
            case Button::LEFT:   return !(button_matrix_[0] & 0x02);
            case Button::UP:     return !(button_matrix_[0] & 0x04);
            case Button::DOWN:   return !(button_matrix_[0] & 0x08);
            case Button::A:      return !(button_matrix_[1] & 0x01);
            case Button::B:      return !(button_matrix_[1] & 0x02);
            case Button::SELECT: return !(button_matrix_[1] & 0x04);
            case Button::START:  return !(button_matrix_[1] & 0x08);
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
        
        Core::u8 result = 0xC0; // Bits 7-6 set
        
        // Set selection bits
        if (!select_actions_) {
            result |= 0x20; // P15 not selected
        }
        if (!select_directions_) {
            result |= 0x10; // P14 not selected
        }
        
        // Read button states based on selection
        if (select_directions_) {
            result |= button_matrix_[0]; // Direction buttons
        } else if (select_actions_) {
            result |= button_matrix_[1]; // Action buttons
        } else {
            result |= 0x0F; // No buttons selected
        }
        
        return result;
    }

    void Joypad::WriteJOYP(Core::u8 value) {
        // Only bits 5 and 4 are writable
        select_actions_ = !(value & 0x20);    // P15 (0 = select action buttons)
        select_directions_ = !(value & 0x10); // P14 (0 = select direction buttons)
    }

} // namespace Emulator::Systems::GameBoy
