# Graphics and PPU Architecture

## Overview

The Universal Gaming Hardware Emulator implements sophisticated Picture Processing Units (PPUs) that accurately emulate the graphics capabilities of classic gaming systems. This includes support for sprite rendering, background layers, color palettes, scrolling, and various visual effects found in retro consoles.

## PPU Architecture Overview

```
┌─────────────────────────────────────────────────────────────┐
│                   Picture Processing Unit                    │
├─────────────────────────────────────────────────────────────┤
│  VRAM → Pattern Tables → Tile Rendering → Frame Buffer      │
│    ↓          ↓             ↓               ↓               │
│  Sprites   Palettes     Background      Composition         │
│  OAM       Colors       Scrolling      Final Image          │
└─────────────────────────────────────────────────────────────┘
```

### Core PPU Interface

```cpp
class IPPU {
public:
    virtual void Step() = 0;
    virtual void Reset() = 0;
    
    // Register access
    virtual Core::u8 ReadRegister(Core::u8 register_id) = 0;
    virtual void WriteRegister(Core::u8 register_id, Core::u8 value) = 0;
    
    // Video output
    virtual const FrameBuffer& GetFrameBuffer() const = 0;
    virtual bool IsFrameReady() const = 0;
    virtual void AcknowledgeFrame() = 0;
    
    // Timing
    virtual Core::u16 GetScanline() const = 0;
    virtual Core::u16 GetCycle() const = 0;
    
    // Interrupts
    virtual bool IsVBlankActive() const = 0;
    virtual bool ShouldGenerateNMI() const = 0;
    
    // Memory access
    virtual Core::u8 ReadVRAM(Core::Address address) = 0;
    virtual void WriteVRAM(Core::Address address, Core::u8 value) = 0;
};
```

## Frame Buffer and Pixel Management

### Pixel Format and Color System

```cpp
struct Pixel {
    Core::u8 r, g, b, a;
    
    Pixel() : r(0), g(0), b(0), a(255) {}
    Pixel(Core::u8 red, Core::u8 green, Core::u8 blue, Core::u8 alpha = 255)
        : r(red), g(green), b(blue), a(alpha) {}
    
    Core::u32 ToRGBA32() const {
        return (r << 24) | (g << 16) | (b << 8) | a;
    }
    
    static Pixel FromRGBA32(Core::u32 color) {
        return Pixel(
            (color >> 24) & 0xFF,
            (color >> 16) & 0xFF,
            (color >> 8) & 0xFF,
            color & 0xFF
        );
    }
};

class FrameBuffer {
public:
    FrameBuffer(Core::u32 width, Core::u32 height);
    
    void SetPixel(Core::u32 x, Core::u32 y, const Pixel& pixel);
    Pixel GetPixel(Core::u32 x, Core::u32 y) const;
    
    void Clear(const Pixel& color = Pixel(0, 0, 0));
    void Present();
    
    // Direct access for performance
    Pixel* GetPixelPtr(Core::u32 x, Core::u32 y);
    const Pixel* GetData() const { return pixels_.data(); }
    
    // Blending modes
    void BlendPixel(Core::u32 x, Core::u32 y, const Pixel& pixel, BlendMode mode);
    
    Core::u32 GetWidth() const { return width_; }
    Core::u32 GetHeight() const { return height_; }
    
private:
    std::vector<Pixel> pixels_;
    Core::u32 width_, height_;
    mutable std::mutex access_mutex_;
};

void FrameBuffer::SetPixel(Core::u32 x, Core::u32 y, const Pixel& pixel) {
    if (x >= width_ || y >= height_) return;
    
    std::lock_guard<std::mutex> lock(access_mutex_);
    pixels_[y * width_ + x] = pixel;
}
```

### Color Palette System

```cpp
class ColorPalette {
public:
    ColorPalette(Core::u32 palette_size);
    
    void SetColor(Core::u8 index, const Pixel& color);
    Pixel GetColor(Core::u8 index) const;
    
    void LoadFromData(const std::vector<Core::u8>& palette_data);
    void SaveToData(std::vector<Core::u8>& palette_data) const;
    
    // Palette effects
    void SetBrightness(Core::f32 brightness);
    void SetContrast(Core::f32 contrast);
    void SetGamma(Core::f32 gamma);
    
private:
    std::vector<Pixel> colors_;
    Core::u32 size_;
    Core::f32 brightness_ = 1.0f;
    Core::f32 contrast_ = 1.0f;
    Core::f32 gamma_ = 1.0f;
    
    Pixel ApplyEffects(const Pixel& original) const;
};

Pixel ColorPalette::ApplyEffects(const Pixel& original) const {
    // Apply brightness
    Core::f32 r = original.r * brightness_;
    Core::f32 g = original.g * brightness_;
    Core::f32 b = original.b * brightness_;
    
    // Apply contrast
    r = (r - 128.0f) * contrast_ + 128.0f;
    g = (g - 128.0f) * contrast_ + 128.0f;
    b = (b - 128.0f) * contrast_ + 128.0f;
    
    // Apply gamma correction
    r = 255.0f * std::pow(r / 255.0f, 1.0f / gamma_);
    g = 255.0f * std::pow(g / 255.0f, 1.0f / gamma_);
    b = 255.0f * std::pow(b / 255.0f, 1.0f / gamma_);
    
    // Clamp values
    r = std::clamp(r, 0.0f, 255.0f);
    g = std::clamp(g, 0.0f, 255.0f);
    b = std::clamp(b, 0.0f, 255.0f);
    
    return Pixel(static_cast<Core::u8>(r), 
                static_cast<Core::u8>(g), 
                static_cast<Core::u8>(b), 
                original.a);
}
```

## NES PPU Implementation

### Core NES PPU

```cpp
class NesPPU : public IPPU {
public:
    NesPPU(Memory::IMemory* vram, Memory::IMemory* oam);
    
    void Step() override;
    void Reset() override;
    
    // Register access ($2000-$2007)
    Core::u8 ReadRegister(Core::u8 register_id) override;
    void WriteRegister(Core::u8 register_id, Core::u8 value) override;
    
    // Video output
    const FrameBuffer& GetFrameBuffer() const override { return frame_buffer_; }
    bool IsFrameReady() const override { return frame_ready_; }
    void AcknowledgeFrame() override { frame_ready_ = false; }
    
    // Timing
    Core::u16 GetScanline() const override { return current_scanline_; }
    Core::u16 GetCycle() const override { return current_cycle_; }
    
private:
    // PPU registers
    struct PPUControl {
        bool nmi_enable = false;
        bool master_slave = false;
        bool sprite_height = false;    // false = 8x8, true = 8x16
        bool bg_pattern_table = false; // false = $0000, true = $1000
        bool sprite_pattern_table = false;
        Core::u8 vram_increment = 1;   // 1 or 32
        Core::u8 nametable_select = 0; // 0-3
    };
    
    struct PPUMask {
        bool greyscale = false;
        bool show_bg_left = false;
        bool show_sprites_left = false;
        bool show_background = false;
        bool show_sprites = false;
        bool emphasize_red = false;
        bool emphasize_green = false;
        bool emphasize_blue = false;
    };
    
    struct PPUStatus {
        bool vblank = false;
        bool sprite_0_hit = false;
        bool sprite_overflow = false;
    };
    
    // Internal state
    PPUControl control_;
    PPUMask mask_;
    PPUStatus status_;
    
    Core::u16 vram_address_ = 0;
    Core::u16 temp_vram_address_ = 0;
    Core::u8 fine_x_scroll_ = 0;
    bool write_toggle_ = false;
    Core::u8 read_buffer_ = 0;
    
    // Timing
    Core::u16 current_scanline_ = 0;
    Core::u16 current_cycle_ = 0;
    Core::u64 frame_count_ = 0;
    bool odd_frame_ = false;
    
    // Video output
    FrameBuffer frame_buffer_;
    bool frame_ready_ = false;
    
    // Memory
    Memory::IMemory* vram_;
    Memory::IMemory* oam_;
    
    // Rendering
    void RenderScanline();
    void RenderBackground();
    void RenderSprites();
    void RenderPixel(Core::u16 x, Core::u16 y);
    
    // Background rendering
    struct BackgroundPixel {
        Core::u8 pattern = 0;
        Core::u8 palette = 0;
        bool priority = false;
    };
    
    BackgroundPixel GetBackgroundPixel(Core::u16 x, Core::u16 y);
    
    // Sprite rendering
    struct Sprite {
        Core::u8 y;
        Core::u8 tile_index;
        Core::u8 attributes;
        Core::u8 x;
        
        bool IsVisible(Core::u16 scanline) const {
            return scanline >= y && scanline < y + GetHeight();
        }
        
        Core::u8 GetHeight() const {
            return (attributes & 0x80) ? 16 : 8; // 8x16 or 8x8
        }
        
        Core::u8 GetPalette() const { return attributes & 0x03; }
        bool HasPriority() const { return !(attributes & 0x20); }
        bool IsFlippedH() const { return attributes & 0x40; }
        bool IsFlippedV() const { return attributes & 0x80; }
    };
    
    std::vector<Sprite> GetVisibleSprites(Core::u16 scanline);
    void RenderSprite(const Sprite& sprite, Core::u16 scanline);
    
    // Pattern table access
    Core::u8 ReadPatternTable(Core::u16 table, Core::u8 tile, Core::u8 row, Core::u8 plane);
    
    // Palette access
    Pixel GetPaletteColor(bool is_sprite, Core::u8 palette, Core::u8 index);
    
    // Timing helpers
    bool IsRenderingEnabled() const {
        return mask_.show_background || mask_.show_sprites;
    }
    
    bool IsVisibleScanline() const {
        return current_scanline_ < 240;
    }
    
    bool IsPreRenderScanline() const {
        return current_scanline_ == 261;
    }
    
    bool IsVBlankScanline() const {
        return current_scanline_ >= 241 && current_scanline_ <= 260;
    }
};
```

### NES PPU Step Function

```cpp
void NesPPU::Step() {
    current_cycle_++;
    
    if (IsVisibleScanline()) {
        if (current_cycle_ <= 256) {
            // Visible portion - render pixel
            RenderPixel(current_cycle_ - 1, current_scanline_);
        } else if (current_cycle_ <= 320) {
            // Horizontal blank - fetch next scanline data
            // In real hardware, this is where tile data is fetched
        } else if (current_cycle_ <= 336) {
            // Pre-render for next scanline
        }
    } else if (IsVBlankScanline()) {
        if (current_scanline_ == 241 && current_cycle_ == 1) {
            // Start of VBlank
            status_.vblank = true;
            frame_ready_ = true;
            
            if (control_.nmi_enable) {
                // Trigger NMI interrupt
                // This would be handled by the CPU
            }
        }
    } else if (IsPreRenderScanline()) {
        if (current_cycle_ == 1) {
            // Clear VBlank flag and sprite hit flags
            status_.vblank = false;
            status_.sprite_0_hit = false;
            status_.sprite_overflow = false;
        }
        
        // Skip cycle 339 on odd frames when rendering is enabled
        if (IsRenderingEnabled() && odd_frame_ && current_cycle_ == 339) {
            current_cycle_ = 340;
        }
    }
    
    // End of scanline
    if (current_cycle_ >= 341) {
        current_cycle_ = 0;
        current_scanline_++;
        
        if (current_scanline_ >= 262) {
            current_scanline_ = 0;
            frame_count_++;
            odd_frame_ = !odd_frame_;
        }
    }
}
```

### Background Rendering

```cpp
BackgroundPixel NesPPU::GetBackgroundPixel(Core::u16 x, Core::u16 y) {
    if (!mask_.show_background) {
        return BackgroundPixel{};
    }
    
    // Calculate tile coordinates
    Core::u16 scroll_x = x + fine_x_scroll_;
    Core::u16 scroll_y = y;
    
    Core::u16 tile_x = scroll_x / 8;
    Core::u16 tile_y = scroll_y / 8;
    Core::u8 fine_x = scroll_x % 8;
    Core::u8 fine_y = scroll_y % 8;
    
    // Get nametable address
    Core::u16 nametable_base = 0x2000 + (control_.nametable_select * 0x400);
    Core::u16 tile_address = nametable_base + (tile_y * 32) + tile_x;
    
    // Read tile index
    Core::u8 tile_index = vram_->Read8(tile_address);
    
    // Get pattern table data
    Core::u16 pattern_base = control_.bg_pattern_table ? 0x1000 : 0x0000;
    Core::u16 pattern_address = pattern_base + (tile_index * 16) + fine_y;
    
    Core::u8 pattern_low = vram_->Read8(pattern_address);
    Core::u8 pattern_high = vram_->Read8(pattern_address + 8);
    
    // Extract pixel from pattern data
    Core::u8 pixel_bit = 7 - fine_x;
    Core::u8 pattern = ((pattern_high >> pixel_bit) & 1) << 1 |
                       ((pattern_low >> pixel_bit) & 1);
    
    if (pattern == 0) {
        return BackgroundPixel{}; // Transparent
    }
    
    // Get attribute table data for palette
    Core::u16 attr_address = nametable_base + 0x3C0 + (tile_y / 4) * 8 + (tile_x / 4);
    Core::u8 attr_byte = vram_->Read8(attr_address);
    
    // Calculate palette from attribute
    Core::u8 attr_shift = ((tile_y % 4) / 2) * 4 + ((tile_x % 4) / 2) * 2;
    Core::u8 palette = (attr_byte >> attr_shift) & 0x03;
    
    return BackgroundPixel{pattern, palette, false};
}
```

### Sprite Rendering

```cpp
void NesPPU::RenderSprite(const Sprite& sprite, Core::u16 scanline) {
    if (!mask_.show_sprites) return;
    
    Core::u8 sprite_y = scanline - sprite.y;
    
    // Handle vertical flipping
    if (sprite.IsFlippedV()) {
        sprite_y = sprite.GetHeight() - 1 - sprite_y;
    }
    
    // Get pattern table address
    Core::u16 pattern_base;
    Core::u8 tile_index = sprite.tile_index;
    
    if (sprite.GetHeight() == 16) {
        // 8x16 sprites
        pattern_base = (tile_index & 1) ? 0x1000 : 0x0000;
        tile_index &= 0xFE;
        if (sprite_y >= 8) {
            tile_index++;
            sprite_y -= 8;
        }
    } else {
        // 8x8 sprites
        pattern_base = control_.sprite_pattern_table ? 0x1000 : 0x0000;
    }
    
    Core::u16 pattern_address = pattern_base + (tile_index * 16) + sprite_y;
    Core::u8 pattern_low = vram_->Read8(pattern_address);
    Core::u8 pattern_high = vram_->Read8(pattern_address + 8);
    
    // Render each pixel of the sprite
    for (Core::u8 x = 0; x < 8; x++) {
        Core::u16 screen_x = sprite.x + x;
        if (screen_x >= 256) continue;
        
        Core::u8 pixel_bit = sprite.IsFlippedH() ? x : (7 - x);
        Core::u8 pattern = ((pattern_high >> pixel_bit) & 1) << 1 |
                          ((pattern_low >> pixel_bit) & 1);
        
        if (pattern == 0) continue; // Transparent pixel
        
        // Get background pixel for priority and sprite 0 hit detection
        BackgroundPixel bg_pixel = GetBackgroundPixel(screen_x, scanline);
        
        // Sprite 0 hit detection
        if (sprite_index == 0 && bg_pixel.pattern != 0 && screen_x != 255) {
            status_.sprite_0_hit = true;
        }
        
        // Priority handling
        if (bg_pixel.pattern != 0 && sprite.HasPriority()) {
            continue; // Background has priority
        }
        
        // Render sprite pixel
        Pixel color = GetPaletteColor(true, sprite.GetPalette(), pattern);
        frame_buffer_.SetPixel(screen_x, scanline, color);
    }
}
```

## Game Boy PPU Implementation

### Game Boy PPU Core

```cpp
class GameBoyPPU : public IPPU {
public:
    GameBoyPPU(Memory::IMemory* vram, Memory::IMemory* oam);
    
    void Step() override;
    void Reset() override;
    
    // Register access
    Core::u8 ReadRegister(Core::u8 register_id) override;
    void WriteRegister(Core::u8 register_id, Core::u8 value) override;
    
private:
    // LCD Control Register (LCDC - $FF40)
    struct LCDControl {
        bool lcd_enable = false;
        bool window_tile_map = false;      // false = $9800, true = $9C00
        bool window_enable = false;
        bool bg_window_tile_data = false;  // false = $8800, true = $8000
        bool bg_tile_map = false;          // false = $9800, true = $9C00
        bool sprite_size = false;          // false = 8x8, true = 8x16
        bool sprite_enable = false;
        bool bg_window_enable = false;
    };
    
    // LCD Status Register (STAT - $FF41)
    struct LCDStatus {
        Core::u8 mode = 0;                 // 0-3: Mode flag
        bool lyc_interrupt = false;        // LY=LYC interrupt enable
        bool mode2_interrupt = false;      // OAM interrupt enable
        bool mode1_interrupt = false;      // VBlank interrupt enable
        bool mode0_interrupt = false;      // HBlank interrupt enable
        bool lyc_flag = false;             // LY=LYC flag
    };
    
    LCDControl lcdc_;
    LCDStatus stat_;
    
    Core::u8 scroll_y_ = 0;               // SCY - $FF42
    Core::u8 scroll_x_ = 0;               // SCX - $FF43
    Core::u8 ly_ = 0;                     // LY - $FF44 (current scanline)
    Core::u8 lyc_ = 0;                    // LYC - $FF45 (LY compare)
    Core::u8 window_y_ = 0;               // WY - $FF4A
    Core::u8 window_x_ = 0;               // WX - $FF4B
    
    // Palettes
    Core::u8 bg_palette_ = 0;             // BGP - $FF47
    Core::u8 sprite_palette_0_ = 0;       // OBP0 - $FF48
    Core::u8 sprite_palette_1_ = 0;       // OBP1 - $FF49
    
    // Timing
    Core::u16 current_cycle_ = 0;
    Core::u16 mode_cycles_ = 0;
    
    // Video output
    FrameBuffer frame_buffer_;
    bool frame_ready_ = false;
    
    // Memory
    Memory::IMemory* vram_;
    Memory::IMemory* oam_;
    
    // Mode handling
    void UpdateMode();
    void EnterMode0(); // HBlank
    void EnterMode1(); // VBlank
    void EnterMode2(); // OAM search
    void EnterMode3(); // Pixel transfer
    
    // Rendering
    void RenderScanline();
    void RenderBackground();
    void RenderWindow();
    void RenderSprites();
    
    // Palette conversion
    Pixel GetShade(Core::u8 palette, Core::u8 shade);
};
```

### Game Boy Rendering

```cpp
void GameBoyPPU::RenderBackground() {
    if (!lcdc_.bg_window_enable) return;
    
    Core::u16 tile_map_base = lcdc_.bg_tile_map ? 0x9C00 : 0x9800;
    Core::u16 tile_data_base = lcdc_.bg_window_tile_data ? 0x8000 : 0x8800;
    bool signed_tiles = !lcdc_.bg_window_tile_data;
    
    Core::u8 y = ly_ + scroll_y_;
    Core::u8 tile_y = y / 8;
    Core::u8 fine_y = y % 8;
    
    for (Core::u16 x = 0; x < 160; x++) {
        Core::u8 bg_x = x + scroll_x_;
        Core::u8 tile_x = bg_x / 8;
        Core::u8 fine_x = bg_x % 8;
        
        // Get tile index
        Core::u16 tile_address = tile_map_base + (tile_y * 32) + tile_x;
        Core::u8 tile_index = vram_->Read8(tile_address);
        
        // Calculate tile data address
        Core::u16 tile_data_address;
        if (signed_tiles) {
            Core::s8 signed_index = static_cast<Core::s8>(tile_index);
            tile_data_address = tile_data_base + ((signed_index + 128) * 16);
        } else {
            tile_data_address = tile_data_base + (tile_index * 16);
        }
        
        // Get pattern data
        Core::u8 pattern_low = vram_->Read8(tile_data_address + (fine_y * 2));
        Core::u8 pattern_high = vram_->Read8(tile_data_address + (fine_y * 2) + 1);
        
        // Extract pixel
        Core::u8 pixel_bit = 7 - fine_x;
        Core::u8 shade = ((pattern_high >> pixel_bit) & 1) << 1 |
                        ((pattern_low >> pixel_bit) & 1);
        
        Pixel color = GetShade(bg_palette_, shade);
        frame_buffer_.SetPixel(x, ly_, color);
    }
}

Pixel GameBoyPPU::GetShade(Core::u8 palette, Core::u8 shade) {
    Core::u8 color_index = (palette >> (shade * 2)) & 0x03;
    
    // Game Boy classic green shades
    switch (color_index) {
        case 0: return Pixel(155, 188, 15);   // Lightest green
        case 1: return Pixel(139, 172, 15);   // Light green
        case 2: return Pixel(48, 98, 48);     // Dark green
        case 3: return Pixel(15, 56, 15);     // Darkest green
        default: return Pixel(0, 0, 0);
    }
}
```

## Advanced Graphics Features

### Scrolling and Window System

```cpp
class ScrollingManager {
public:
    void SetBackgroundScroll(Core::u16 x, Core::u16 y);
    void SetWindowPosition(Core::u16 x, Core::u16 y);
    
    // Multi-layer scrolling (for systems that support it)
    void SetLayerScroll(Core::u8 layer, Core::u16 x, Core::u16 y);
    
    // Parallax scrolling effects
    void SetParallaxLayer(Core::u8 layer, Core::f32 speed_multiplier);
    
    // Per-scanline scrolling for raster effects
    void SetScanlineScroll(Core::u16 scanline, Core::u16 x, Core::u16 y);
    
private:
    struct ScrollState {
        Core::u16 x = 0;
        Core::u16 y = 0;
        Core::f32 speed = 1.0f;
        bool enabled = true;
    };
    
    ScrollState background_scroll_;
    ScrollState window_scroll_;
    std::array<ScrollState, 4> layer_scrolls_;
    std::unordered_map<Core::u16, std::pair<Core::u16, Core::u16>> scanline_scrolls_;
};
```

### Sprite Management

```cpp
class SpriteManager {
public:
    struct SpriteData {
        Core::u8 x, y;
        Core::u8 tile_index;
        Core::u8 attributes;
        Core::u8 priority;
        bool visible;
    };
    
    void SetSprite(Core::u8 sprite_id, const SpriteData& data);
    SpriteData GetSprite(Core::u8 sprite_id) const;
    
    std::vector<SpriteData> GetVisibleSprites(Core::u16 scanline) const;
    
    // Sprite effects
    void SetSpriteFlip(Core::u8 sprite_id, bool horizontal, bool vertical);
    void SetSpritePalette(Core::u8 sprite_id, Core::u8 palette);
    void SetSpritePriority(Core::u8 sprite_id, Core::u8 priority);
    
    // Hardware limitations
    void SetMaxSpritesPerScanline(Core::u8 max_sprites);
    void SetSpriteEvaluation(bool enable_8_sprite_limit);
    
private:
    std::array<SpriteData, 64> sprites_; // Maximum sprite count
    Core::u8 max_sprites_per_scanline_ = 8;
    bool enforce_sprite_limits_ = true;
};
```

### Special Effects System

```cpp
class EffectsProcessor {
public:
    // Color effects
    void ApplyColorMatrix(const std::array<Core::f32, 16>& matrix);
    void SetBrightness(Core::f32 brightness);
    void SetContrast(Core::f32 contrast);
    void SetSaturation(Core::f32 saturation);
    
    // Mosaic effect (for systems that support it)
    void SetMosaicSize(Core::u8 horizontal, Core::u8 vertical);
    
    // Transparency and blending
    void SetAlphaBlending(Core::u8 layer1, Core::u8 layer2, Core::f32 alpha);
    void SetAdditiveBlending(Core::u8 layer, Core::f32 intensity);
    
    // Window effects
    void SetWindowMask(const std::vector<std::vector<bool>>& mask);
    void SetColorWindow(Core::u8 window_id, const Pixel& color);
    
    // Post-processing filters
    void ApplyScanlineEffect(Core::f32 intensity);
    void ApplyPhosphorGlow(Core::f32 persistence);
    void ApplyNTSCFilter(bool enable);
    
private:
    struct EffectState {
        std::array<Core::f32, 16> color_matrix_;
        Core::f32 brightness_ = 1.0f;
        Core::f32 contrast_ = 1.0f;
        Core::f32 saturation_ = 1.0f;
        
        Core::u8 mosaic_h_ = 1;
        Core::u8 mosaic_v_ = 1;
        
        bool scanlines_enabled_ = false;
        Core::f32 scanline_intensity_ = 0.5f;
        
        bool phosphor_enabled_ = false;
        Core::f32 phosphor_persistence_ = 0.8f;
    };
    
    EffectState state_;
    FrameBuffer previous_frame_;
    
    Pixel ProcessPixel(const Pixel& input, Core::u32 x, Core::u32 y);
};
```

## Performance Optimizations

### Tile Caching System

```cpp
class TileCache {
public:
    TileCache(Core::u32 cache_size = 512);
    
    struct CachedTile {
        std::array<Core::u8, 64> pixels; // 8x8 tile
        Core::u32 checksum;
        bool valid;
    };
    
    const CachedTile* GetTile(Core::u16 tile_address, const Memory::IMemory* vram);
    void InvalidateTile(Core::u16 tile_address);
    void InvalidateAll();
    
    // Statistics
    Core::f64 GetHitRatio() const;
    void ResetStatistics();
    
private:
    std::unordered_map<Core::u16, CachedTile> cache_;
    Core::u32 max_cache_size_;
    
    mutable Core::u64 hits_ = 0;
    mutable Core::u64 misses_ = 0;
    
    Core::u32 CalculateChecksum(Core::u16 tile_address, const Memory::IMemory* vram);
};
```

### Dirty Rectangle Tracking

```cpp
class DirtyRectTracker {
public:
    struct Rectangle {
        Core::u16 x, y, width, height;
        
        bool Intersects(const Rectangle& other) const {
            return x < other.x + other.width &&
                   x + width > other.x &&
                   y < other.y + other.height &&
                   y + height > other.y;
        }
        
        Rectangle Union(const Rectangle& other) const {
            Core::u16 left = std::min(x, other.x);
            Core::u16 top = std::min(y, other.y);
            Core::u16 right = std::max(x + width, other.x + other.width);
            Core::u16 bottom = std::max(y + height, other.y + other.height);
            
            return Rectangle{left, top, right - left, bottom - top};
        }
    };
    
    void MarkDirty(const Rectangle& rect);
    void MarkDirty(Core::u16 x, Core::u16 y, Core::u16 width, Core::u16 height);
    
    std::vector<Rectangle> GetDirtyRegions() const;
    void ClearDirtyRegions();
    
    // Optimization: merge overlapping rectangles
    void OptimizeDirtyRegions();
    
private:
    std::vector<Rectangle> dirty_regions_;
    bool needs_optimization_ = false;
};
```

## Video Output and Display

### Display Interface

```cpp
class IDisplay {
public:
    virtual void Present(const FrameBuffer& frame_buffer) = 0;
    virtual void SetVSync(bool enable) = 0;
    virtual void SetScaling(Core::f32 scale_x, Core::f32 scale_y) = 0;
    virtual void SetFiltering(FilterMode mode) = 0;
    
    virtual Core::u32 GetDisplayWidth() const = 0;
    virtual Core::u32 GetDisplayHeight() const = 0;
    virtual Core::f32 GetRefreshRate() const = 0;
};

enum class FilterMode {
    NEAREST_NEIGHBOR,
    BILINEAR,
    SCANLINES,
    CRT_SIMULATION,
    PIXEL_PERFECT
};
```

### Frame Rate Management

```cpp
class FrameRateManager {
public:
    FrameRateManager(Core::f64 target_fps);
    
    void BeginFrame();
    void EndFrame();
    
    void SetTargetFPS(Core::f64 fps);
    Core::f64 GetCurrentFPS() const;
    Core::f64 GetFrameTime() const;
    
    // Frame skipping for performance
    bool ShouldSkipFrame() const;
    void SetMaxFrameSkip(Core::u32 max_skip);
    
private:
    Core::f64 target_fps_;
    Core::f64 target_frame_time_;
    
    std::chrono::high_resolution_clock::time_point frame_start_;
    std::chrono::high_resolution_clock::time_point last_frame_;
    
    Core::f64 current_fps_ = 0.0;
    Core::u32 frame_count_ = 0;
    Core::u32 consecutive_skips_ = 0;
    Core::u32 max_frame_skip_ = 2;
    
    std::queue<Core::f64> frame_times_;
    static constexpr size_t FRAME_TIME_HISTORY = 60;
};
```

The graphics and PPU architecture provides accurate emulation of classic gaming system video capabilities while offering modern enhancements and optimizations for contemporary hardware. The modular design allows for easy extension to support additional systems and graphical features.
