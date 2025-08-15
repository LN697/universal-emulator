#include "ppu/ppu.hpp"
#include <algorithm>
#include <cstring>

namespace Emulator::PPU {

    //==============================================
    // Palette Implementation
    //==============================================
    
    Palette::Palette(Core::u32 palette_count) {
        palettes_.resize(palette_count);
        Reset();
    }
    
    void Palette::SetColor(Core::u8 palette_id, Core::u8 color_index, const Color& color) {
        if (palette_id < palettes_.size() && color_index < COLORS_PER_PALETTE) {
            palettes_[palette_id][color_index] = color;
        }
    }
    
    Color Palette::GetColor(Core::u8 palette_id, Core::u8 color_index) const {
        if (palette_id < palettes_.size() && color_index < COLORS_PER_PALETTE) {
            return palettes_[palette_id][color_index];
        }
        return Color(0, 0, 0);
    }
    
    void Palette::LoadPalette(Core::u8 palette_id, const std::array<Color, COLORS_PER_PALETTE>& colors) {
        if (palette_id < palettes_.size()) {
            palettes_[palette_id] = colors;
        }
    }
    
    const std::array<Color, Palette::COLORS_PER_PALETTE>& Palette::GetPalette(Core::u8 palette_id) const {
        if (palette_id < palettes_.size()) {
            return palettes_[palette_id];
        }
        static const std::array<Color, COLORS_PER_PALETTE> empty_palette{};
        return empty_palette;
    }
    
    void Palette::Reset() {
        for (auto& palette : palettes_) {
            palette.fill(Color(0, 0, 0));
        }
    }
    
    //==============================================
    // VRAM Implementation
    //==============================================
    
    VRAM::VRAM(Core::u32 size) {
        data_.resize(size, 0x00);
    }
    
    Core::u8 VRAM::Read(Core::Address address) const {
        if (address < data_.size()) {
            return data_[address];
        }
        return 0x00;
    }
    
    void VRAM::Write(Core::Address address, Core::u8 value) {
        if (address < data_.size()) {
            data_[address] = value;
        }
    }
    
    bool VRAM::ReadBlock(Core::Address address, Core::u8* buffer, Core::u32 size) const {
        if (address + size > data_.size()) {
            return false;
        }
        std::memcpy(buffer, data_.data() + address, size);
        return true;
    }
    
    bool VRAM::WriteBlock(Core::Address address, const Core::u8* buffer, Core::u32 size) {
        if (address + size > data_.size()) {
            return false;
        }
        std::memcpy(data_.data() + address, buffer, size);
        return true;
    }
    
    void VRAM::Clear() {
        std::fill(data_.begin(), data_.end(), 0x00);
    }
    
    Tile VRAM::GetTile(Core::u16 tile_id, Core::Address pattern_table_base) const {
        Tile tile;
        Core::Address tile_addr = pattern_table_base + (tile_id * 16); // Each tile is 16 bytes
        
        for (Core::u8 y = 0; y < Tile::TILE_SIZE; ++y) {
            Core::u8 low_byte = Read(tile_addr + y);
            Core::u8 high_byte = Read(tile_addr + y + 8);
            
            for (Core::u8 x = 0; x < Tile::TILE_SIZE; ++x) {
                Core::u8 bit = 7 - x;
                Core::u8 pixel = ((low_byte >> bit) & 1) | (((high_byte >> bit) & 1) << 1);
                tile.SetPixel(x, y, pixel);
            }
        }
        
        return tile;
    }
    
    void VRAM::SetTile(Core::u16 tile_id, Core::Address pattern_table_base, const Tile& tile) {
        Core::Address tile_addr = pattern_table_base + (tile_id * 16);
        
        for (Core::u8 y = 0; y < Tile::TILE_SIZE; ++y) {
            Core::u8 low_byte = 0, high_byte = 0;
            
            for (Core::u8 x = 0; x < Tile::TILE_SIZE; ++x) {
                Core::u8 pixel = tile.GetPixel(x, y);
                Core::u8 bit = 7 - x;
                
                if (pixel & 1) low_byte |= (1 << bit);
                if (pixel & 2) high_byte |= (1 << bit);
            }
            
            Write(tile_addr + y, low_byte);
            Write(tile_addr + y + 8, high_byte);
        }
    }
    
    Core::u8 VRAM::GetNameTableEntry(Core::u16 x, Core::u16 y, Core::Address name_table_base) const {
        // Assuming 32x30 name table
        if (x >= 32 || y >= 30) return 0;
        Core::Address address = name_table_base + static_cast<Core::Address>(y * 32 + x);
        return Read(address);
    }
    
    void VRAM::SetNameTableEntry(Core::u16 x, Core::u16 y, Core::Address name_table_base, Core::u8 tile_id) {
        if (x >= 32 || y >= 30) return;
        Core::Address address = name_table_base + static_cast<Core::Address>(y * 32 + x);
        Write(address, tile_id);
    }
    
    //==============================================
    // SpriteManager Implementation
    //==============================================
    
    SpriteManager::SpriteManager() {
        Reset();
    }
    
    void SpriteManager::SetSprite(Core::u8 sprite_id, const Sprite& sprite) {
        if (sprite_id < MAX_SPRITES) {
            sprites_[sprite_id] = sprite;
        }
    }
    
    const Sprite& SpriteManager::GetSprite(Core::u8 sprite_id) const {
        if (sprite_id < MAX_SPRITES) {
            return sprites_[sprite_id];
        }
        static const Sprite empty_sprite;
        return empty_sprite;
    }
    
    void SpriteManager::SetSpriteVisibility(Core::u8 sprite_id, bool visible) {
        if (sprite_id < MAX_SPRITES) {
            sprites_[sprite_id].visible = visible;
        }
    }
    
    bool SpriteManager::IsSpriteVisible(Core::u8 sprite_id) const {
        if (sprite_id < MAX_SPRITES) {
            return sprites_[sprite_id].visible;
        }
        return false;
    }
    
    std::vector<Core::u8> SpriteManager::GetSpritesOnLine(Core::u16 line) const {
        std::vector<Core::u8> sprites_on_line;
        
        for (Core::u8 i = 0; i < MAX_SPRITES; ++i) {
            const Sprite& sprite = sprites_[i];
            if (sprite.visible && sprite.y <= line && line < sprite.y + 8) {
                sprites_on_line.push_back(i);
                if (sprites_on_line.size() >= MAX_SPRITES_PER_LINE) {
                    break; // Sprite limit per scanline
                }
            }
        }
        
        return sprites_on_line;
    }
    
    void SpriteManager::Reset() {
        sprites_.fill(Sprite{});
    }
    
    void SpriteManager::WriteOAM(Core::Address address, Core::u8 value) {
        if (address >= MAX_SPRITES * 4) return; // Each sprite has 4 bytes
        
        Core::u8 sprite_id = static_cast<Core::u8>(address / 4);
        Core::u8 byte_offset = static_cast<Core::u8>(address % 4);
        
        switch (byte_offset) {
            case 0: sprites_[sprite_id].y = value; break;
            case 1: sprites_[sprite_id].tile_id = value; break;
            case 2: sprites_[sprite_id].attributes = value; 
                    sprites_[sprite_id].palette = (value & 0x03);
                    sprites_[sprite_id].priority = (value >> 5) & 1;
                    sprites_[sprite_id].flip_horizontal = (value >> 6) & 1;
                    sprites_[sprite_id].flip_vertical = (value >> 7) & 1;
                    break;
            case 3: sprites_[sprite_id].x = value; break;
        }
    }
    
    Core::u8 SpriteManager::ReadOAM(Core::Address address) const {
        if (address >= MAX_SPRITES * 4) return 0;
        
        Core::u8 sprite_id = static_cast<Core::u8>(address / 4);
        Core::u8 byte_offset = static_cast<Core::u8>(address % 4);
        
        const Sprite& sprite = sprites_[sprite_id];
        
        switch (byte_offset) {
            case 0: return sprite.y;
            case 1: return sprite.tile_id;
            case 2: return sprite.attributes;
            case 3: return sprite.x;
            default: return 0;
        }
    }
    
    //==============================================
    // FrameBuffer Implementation
    //==============================================
    
    FrameBuffer::FrameBuffer(Core::u32 width, Core::u32 height)
        : width_(width), height_(height), frame_ready_(false) {
        buffer_.resize(width_ * height_, Color(0, 0, 0));
    }
    
    void FrameBuffer::SetPixel(Core::u32 x, Core::u32 y, const Color& color) {
        if (x < width_ && y < height_) {
            buffer_[y * width_ + x] = color;
        }
    }
    
    Color FrameBuffer::GetPixel(Core::u32 x, Core::u32 y) const {
        if (x < width_ && y < height_) {
            return buffer_[y * width_ + x];
        }
        return Color(0, 0, 0);
    }
    
    void FrameBuffer::Clear(const Color& color) {
        std::fill(buffer_.begin(), buffer_.end(), color);
        frame_ready_ = false;
    }
    
    void FrameBuffer::Present() {
        frame_ready_ = true;
    }
    
    //==============================================
    // IPPU Implementation
    //==============================================
    
    IPPU::IPPU(const std::string& name, Core::u32 screen_width, Core::u32 screen_height)
        : Core::Component(name),
          screen_width_(screen_width), screen_height_(screen_height) {
    }
    
    //==============================================
    // GenericPPU Implementation
    //==============================================
    
    GenericPPU::GenericPPU(const std::string& name, Core::u32 screen_width, 
                           Core::u32 screen_height, Core::u32 vram_size)
        : IPPU(name, screen_width, screen_height) {
        frame_buffer_ = std::make_unique<FrameBuffer>(screen_width_, screen_height_);
        vram_ = std::make_unique<VRAM>(vram_size);
        palette_ = std::make_unique<Palette>(8);  // 8 palettes with 16 colors each
        sprite_manager_ = std::make_unique<SpriteManager>();
        
        Reset();
    }

    bool GenericPPU::Initialize() {
        return true;
    }

    void GenericPPU::Reset() {
        scanline_cycles_ = 0;
        current_scanline_ = 0;
        vblank_active_ = false;
        
        // Clear frame buffer
        frame_buffer_->Clear(Color(0, 0, 0));
        
        // Reset VRAM
        vram_->Clear();
        
        // Reset registers
        registers_.Reset();
        
        // Clear sprites
        sprite_manager_->Reset();
    }

    void GenericPPU::Shutdown() {
        // Nothing special needed for shutdown
    }

    Core::CycleCount GenericPPU::Step(Core::CycleCount cycles) {
        Core::CycleCount executed = 0;
        
        while (executed < cycles) {
            scanline_cycles_++;
            executed++;
            
            if (scanline_cycles_ >= cycles_per_scanline_) {
                scanline_cycles_ = 0;
                current_scanline_++;
                
                if (current_scanline_ < visible_scanlines_) {
                    // Render visible scanline
                    RenderScanline(current_scanline_);
                } else if (current_scanline_ == vblank_start_line_) {
                    // Enter VBlank
                    EnterVBlank();
                } else if (current_scanline_ >= scanlines_per_frame_) {
                    // End of frame
                    current_scanline_ = 0;
                    ExitVBlank();
                    RenderFrame();
                }
                
                UpdateTimings();
            }
        }
        
        return executed;
    }

    bool GenericPPU::SaveState(std::vector<Core::u8>& state) const {
        // Calculate required size
        size_t required_size = sizeof(PPURegisters) + 
                              sizeof(Core::CycleCount) + 
                              sizeof(Core::u16) + 
                              sizeof(bool) +
                              vram_->GetSize() +
                              palette_->GetPaletteCount() * Palette::COLORS_PER_PALETTE * sizeof(Color) +
                              frame_buffer_->GetWidth() * frame_buffer_->GetHeight() * sizeof(Color);
        
        state.resize(required_size);
        size_t offset = 0;
        
        // Save registers
        std::memcpy(state.data() + offset, &registers_, sizeof(PPURegisters));
        offset += sizeof(PPURegisters);
        
        // Save timing state
        std::memcpy(state.data() + offset, &scanline_cycles_, sizeof(Core::CycleCount));
        offset += sizeof(Core::CycleCount);
        
        std::memcpy(state.data() + offset, &current_scanline_, sizeof(Core::u16));
        offset += sizeof(Core::u16);
        
        std::memcpy(state.data() + offset, &vblank_active_, sizeof(bool));
        offset += sizeof(bool);
        
        // Save VRAM
        for (Core::u32 i = 0; i < vram_->GetSize(); ++i) {
            state[offset++] = vram_->Read(i);
        }
        
        // Save palette
        for (Core::u32 p = 0; p < palette_->GetPaletteCount(); ++p) {
            for (Core::u32 c = 0; c < Palette::COLORS_PER_PALETTE; ++c) {
                Color color = palette_->GetColor(static_cast<Core::u8>(p), static_cast<Core::u8>(c));
                std::memcpy(state.data() + offset, &color, sizeof(Color));
                offset += sizeof(Color);
            }
        }
        
        // Save frame buffer
        for (Core::u32 y = 0; y < frame_buffer_->GetHeight(); ++y) {
            for (Core::u32 x = 0; x < frame_buffer_->GetWidth(); ++x) {
                Color pixel = frame_buffer_->GetPixel(x, y);
                std::memcpy(state.data() + offset, &pixel, sizeof(Color));
                offset += sizeof(Color);
            }
        }
        
        return true;
    }

    bool GenericPPU::LoadState(const std::vector<Core::u8>& state) {
        if (state.size() < GetStateSize()) {
            return false;
        }
        
        size_t offset = 0;
        
        // Load registers
        std::memcpy(&registers_, state.data() + offset, sizeof(PPURegisters));
        offset += sizeof(PPURegisters);
        
        // Load timing state
        std::memcpy(&scanline_cycles_, state.data() + offset, sizeof(Core::CycleCount));
        offset += sizeof(Core::CycleCount);
        
        std::memcpy(&current_scanline_, state.data() + offset, sizeof(Core::u16));
        offset += sizeof(Core::u16);
        
        std::memcpy(&vblank_active_, state.data() + offset, sizeof(bool));
        offset += sizeof(bool);
        
        // Load VRAM
        for (Core::u32 i = 0; i < vram_->GetSize(); ++i) {
            vram_->Write(i, state[offset++]);
        }
        
        // Load palette
        for (Core::u32 p = 0; p < palette_->GetPaletteCount(); ++p) {
            for (Core::u32 c = 0; c < Palette::COLORS_PER_PALETTE; ++c) {
                Color color;
                std::memcpy(&color, state.data() + offset, sizeof(Color));
                palette_->SetColor(static_cast<Core::u8>(p), static_cast<Core::u8>(c), color);
                offset += sizeof(Color);
            }
        }
        
        // Load frame buffer
        for (Core::u32 y = 0; y < frame_buffer_->GetHeight(); ++y) {
            for (Core::u32 x = 0; x < frame_buffer_->GetWidth(); ++x) {
                Color pixel;
                std::memcpy(&pixel, state.data() + offset, sizeof(Color));
                frame_buffer_->SetPixel(x, y, pixel);
                offset += sizeof(Color);
            }
        }
        
        return true;
    }

    size_t GenericPPU::GetStateSize() const {
        return sizeof(PPURegisters) + 
               sizeof(Core::CycleCount) + 
               sizeof(Core::u16) + 
               sizeof(bool) +
               vram_->GetSize() +
               palette_->GetPaletteCount() * Palette::COLORS_PER_PALETTE * sizeof(Color) +
               frame_buffer_->GetWidth() * frame_buffer_->GetHeight() * sizeof(Color);
    }

    void GenericPPU::RenderFrame() {
        // Complete frame rendering
        frame_buffer_->Present();
    }

    void GenericPPU::RenderScanline(Core::u16 line) {
        if (line >= visible_scanlines_) return;
        
        // Render background first
        RenderBackground(line);
        
        // Then render sprites
        RenderSprites(line);
    }

    void GenericPPU::RenderSprites(Core::u16 line) {
        std::vector<Core::u8> sprites_on_line = sprite_manager_->GetSpritesOnLine(line);
        
        for (Core::u8 sprite_id : sprites_on_line) {
            const Sprite& sprite = sprite_manager_->GetSprite(sprite_id);
            Core::u16 sprite_line = line - sprite.y;
            
            // Get sprite tile
            Tile tile = vram_->GetTile(sprite.tile_id, 0x1000); // Pattern table 1
            
            // Render sprite pixels
            for (Core::u8 x = 0; x < Tile::TILE_SIZE; ++x) {
                Core::u8 pixel = tile.GetPixel(x, static_cast<Core::u8>(sprite_line));
                if (pixel != 0) { // Transparent pixels are 0
                    Color color = palette_->GetColor(sprite.palette, pixel);
                    frame_buffer_->SetPixel(sprite.x + x, line, color);
                }
            }
        }
    }

    void GenericPPU::RenderBackground(Core::u16 line) {
        // Simple background rendering - fill with background color
        Color bg_color = palette_->GetColor(0, 0); // Background palette, color 0
        
        for (Core::u32 x = 0; x < screen_width_; ++x) {
            frame_buffer_->SetPixel(x, line, bg_color);
        }
    }

    Core::u8 GenericPPU::ReadRegister(Core::Address address) {
        // PPU register access implementation
        Core::u16 reg = address & 0x7; // PPU registers repeat every 8 bytes
        
        switch (reg) {
            case 0x2: // PPUSTATUS
                {
                    Core::u8 status = registers_.status;
                    registers_.status &= 0x7F; // Clear VBlank flag on read
                    return status;
                }
            case 0x4: // OAMDATA
                return registers_.oam_data;
            case 0x7: // PPUDATA
                return registers_.vram_data;
            default:
                return 0x00;
        }
    }

    void GenericPPU::WriteRegister(Core::Address address, Core::u8 value) {
        Core::u16 reg = address & 0x7;
        
        switch (reg) {
            case 0x0: // PPUCTRL
                registers_.control = value;
                break;
            case 0x1: // PPUMASK
                registers_.mask = value;
                break;
            case 0x3: // OAMADDR
                registers_.oam_address = value;
                break;
            case 0x4: // OAMDATA
                registers_.oam_data = value;
                sprite_manager_->WriteOAM(registers_.oam_address, value);
                break;
            case 0x5: // PPUSCROLL
                if (!registers_.write_toggle) {
                    registers_.scroll_x = value;
                } else {
                    registers_.scroll_y = value;
                }
                registers_.write_toggle = !registers_.write_toggle;
                break;
            case 0x6: // PPUADDR
                if (!registers_.write_toggle) {
                    registers_.temp_address = (registers_.temp_address & 0x00FF) | (static_cast<Core::u16>(value) << 8);
                } else {
                    registers_.temp_address = (registers_.temp_address & 0xFF00) | value;
                    registers_.vram_address = registers_.temp_address;
                }
                registers_.write_toggle = !registers_.write_toggle;
                break;
            case 0x7: // PPUDATA
                registers_.vram_data = value;
                WriteVRAM(registers_.vram_address, value);
                registers_.vram_address++; // Auto-increment
                break;
        }
    }

    Core::u8 GenericPPU::ReadVRAM(Core::Address address) {
        return vram_->Read(address);
    }

    void GenericPPU::WriteVRAM(Core::Address address, Core::u8 value) {
        vram_->Write(address, value);
    }

    void GenericPPU::SetPaletteColor(Core::u8 palette_id, Core::u8 color_index, const Color& color) {
        palette_->SetColor(palette_id, color_index, color);
    }

    Color GenericPPU::GetPaletteColor(Core::u8 palette_id, Core::u8 color_index) const {
        return palette_->GetColor(palette_id, color_index);
    }

    const FrameBuffer& GenericPPU::GetFrameBuffer() const {
        return *frame_buffer_;
    }

    bool GenericPPU::IsFrameReady() const {
        return frame_buffer_->IsFrameReady();
    }

    void GenericPPU::AcknowledgeFrame() {
        frame_buffer_->MarkFrameProcessed();
    }

    void GenericPPU::SetVBlankCallback(std::function<void()> callback) {
        vblank_callback_ = callback;
    }

    void GenericPPU::SetHBlankCallback(std::function<void()> callback) {
        hblank_callback_ = callback;
    }

    bool GenericPPU::IsVBlankActive() const {
        return vblank_active_;
    }

    bool GenericPPU::IsRenderingEnabled() const {
        return (registers_.mask & 0x18) != 0; // Background or sprite rendering enabled
    }

    void GenericPPU::SetScreenDimensions(Core::u32 width, Core::u32 height) {
        screen_width_ = width;
        screen_height_ = height;
        frame_buffer_ = std::make_unique<FrameBuffer>(width, height);
    }

    std::pair<Core::u32, Core::u32> GenericPPU::GetScreenDimensions() const {
        return {screen_width_, screen_height_};
    }

    void GenericPPU::UpdateTimings() {
        // Process any timing updates
    }

    void GenericPPU::ProcessScanline() {
        // Process current scanline
    }

    void GenericPPU::EnterVBlank() {
        vblank_active_ = true;
        registers_.status |= 0x80; // Set VBlank flag
        
        if (vblank_callback_) {
            vblank_callback_();
        }
    }

    void GenericPPU::ExitVBlank() {
        vblank_active_ = false;
        registers_.status &= 0x7F; // Clear VBlank flag
    }

    Color GenericPPU::GetBackgroundPixel(Core::u16 x, Core::u16 y) {
        // Simple background pixel getter
        (void)x; (void)y; // Suppress unused parameter warnings
        return palette_->GetColor(0, 0);
    }

    Color GenericPPU::GetSpritePixel(Core::u16 x, Core::u16 y, Core::u8& priority) {
        // Simple sprite pixel getter
        (void)x; (void)y; // Suppress unused parameter warnings
        priority = 0;
        return Color(0, 0, 0, 0); // Transparent
    }

    Tile GenericPPU::GetTileFromPattern(Core::u8 tile_id, Core::Address pattern_table_base) {
        return vram_->GetTile(tile_id, pattern_table_base);
    }

    void GenericPPU::RenderTile(const Tile& tile, Core::u16 screen_x, Core::u16 screen_y, Core::u8 palette_id) {
        for (Core::u8 y = 0; y < Tile::TILE_SIZE; ++y) {
            for (Core::u8 x = 0; x < Tile::TILE_SIZE; ++x) {
                Core::u8 pixel = tile.GetPixel(x, y);
                if (pixel != 0) {
                    Color color = GetPaletteColor(palette_id, pixel);
                    frame_buffer_->SetPixel(screen_x + x, screen_y + y, color);
                }
            }
        }
    }

} // namespace Emulator::PPU
