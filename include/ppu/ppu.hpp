#pragma once

#include "core/types.hpp"
#include "core/component.hpp"
#include <vector>
#include <array>
#include <memory>

namespace Emulator::PPU {
    /**
     * @brief Color representation
     */
    struct Color {
        Core::u8 r, g, b, a;
        
        Color() : r(0), g(0), b(0), a(255) {}
        Color(Core::u8 red, Core::u8 green, Core::u8 blue, Core::u8 alpha = 255)
            : r(red), g(green), b(blue), a(alpha) {}
            
        Core::u32 ToRGBA() const {
            return (static_cast<Core::u32>(r) << 24) |
                   (static_cast<Core::u32>(g) << 16) |
                   (static_cast<Core::u32>(b) << 8) |
                   static_cast<Core::u32>(a);
        }
        
        static Color FromRGBA(Core::u32 rgba) {
            return Color(
                static_cast<Core::u8>((rgba >> 24) & 0xFF),
                static_cast<Core::u8>((rgba >> 16) & 0xFF),
                static_cast<Core::u8>((rgba >> 8) & 0xFF),
                static_cast<Core::u8>(rgba & 0xFF)
            );
        }
    };
    
    /**
     * @brief Sprite attributes
     */
    struct Sprite {
        Core::u8 x, y;
        Core::u8 tile_id;
        Core::u8 attributes;
        bool visible = true;
        Core::u8 priority = 0;
        bool flip_horizontal = false;
        bool flip_vertical = false;
        Core::u8 palette = 0;
        
        Sprite() : x(0), y(0), tile_id(0), attributes(0) {}
    };
    
    /**
     * @brief Tile data structure
     */
    struct Tile {
        static constexpr Core::u32 TILE_SIZE = 8; // 8x8 pixels
        static constexpr Core::u32 TILE_DATA_SIZE = TILE_SIZE * TILE_SIZE;
        
        std::array<Core::u8, TILE_DATA_SIZE> data;
        Core::u8 palette_id = 0;
        
        Tile() { data.fill(0); }
        
        Core::u8 GetPixel(Core::u8 x, Core::u8 y) const {
            if (x >= TILE_SIZE || y >= TILE_SIZE) return 0;
            return data[y * TILE_SIZE + x];
        }
        
        void SetPixel(Core::u8 x, Core::u8 y, Core::u8 color) {
            if (x >= TILE_SIZE || y >= TILE_SIZE) return;
            data[y * TILE_SIZE + x] = color;
        }
    };
    
    /**
     * @brief Palette management
     */
    class Palette {
    public:
        static constexpr Core::u32 COLORS_PER_PALETTE = 16;
        
        explicit Palette(Core::u32 palette_count = 8);
        
        void SetColor(Core::u8 palette_id, Core::u8 color_index, const Color& color);
        Color GetColor(Core::u8 palette_id, Core::u8 color_index) const;
        
        void LoadPalette(Core::u8 palette_id, const std::array<Color, COLORS_PER_PALETTE>& colors);
        const std::array<Color, COLORS_PER_PALETTE>& GetPalette(Core::u8 palette_id) const;
        
        void Reset();
        Core::u32 GetPaletteCount() const { return static_cast<Core::u32>(palettes_.size()); }
        
    private:
        std::vector<std::array<Color, COLORS_PER_PALETTE>> palettes_;
    };
    
    /**
     * @brief Video memory (VRAM) manager
     */
    class VRAM {
    public:
        explicit VRAM(Core::u32 size);
        
        Core::u8 Read(Core::Address address) const;
        void Write(Core::Address address, Core::u8 value);
        
        bool ReadBlock(Core::Address address, Core::u8* buffer, Core::u32 size) const;
        bool WriteBlock(Core::Address address, const Core::u8* buffer, Core::u32 size);
        
        void Clear();
        Core::u32 GetSize() const { return static_cast<Core::u32>(data_.size()); }
        
        // Pattern table access (for tiles)
        Tile GetTile(Core::u16 tile_id, Core::Address pattern_table_base) const;
        void SetTile(Core::u16 tile_id, Core::Address pattern_table_base, const Tile& tile);
        
        // Name table access (for background maps)
        Core::u8 GetNameTableEntry(Core::u16 x, Core::u16 y, Core::Address name_table_base) const;
        void SetNameTableEntry(Core::u16 x, Core::u16 y, Core::Address name_table_base, Core::u8 tile_id);
        
    private:
        std::vector<Core::u8> data_;
    };
    
    /**
     * @brief Sprite management
     */
    class SpriteManager {
    public:
        static constexpr Core::u32 MAX_SPRITES = 64;
        static constexpr Core::u32 MAX_SPRITES_PER_LINE = 8;
        
        SpriteManager();
        
        void SetSprite(Core::u8 sprite_id, const Sprite& sprite);
        const Sprite& GetSprite(Core::u8 sprite_id) const;
        
        void SetSpriteVisibility(Core::u8 sprite_id, bool visible);
        bool IsSpriteVisible(Core::u8 sprite_id) const;
        
        std::vector<Core::u8> GetSpritesOnLine(Core::u16 line) const;
        void Reset();
        
        // OAM (Object Attribute Memory) access
        void WriteOAM(Core::Address address, Core::u8 value);
        Core::u8 ReadOAM(Core::Address address) const;
        
    private:
        std::array<Sprite, MAX_SPRITES> sprites_;
    };
    
    /**
     * @brief PPU registers and control
     */
    struct PPURegisters {
        // Control registers
        Core::u8 control = 0;
        Core::u8 mask = 0;
        Core::u8 status = 0;
        
        // Scroll registers
        Core::u8 scroll_x = 0;
        Core::u8 scroll_y = 0;
        
        // Address registers
        Core::u16 vram_address = 0;
        Core::u8 vram_data = 0;
        
        // OAM registers
        Core::u8 oam_address = 0;
        Core::u8 oam_data = 0;
        
        // Internal registers
        Core::u16 temp_address = 0;
        Core::u8 fine_x = 0;
        bool write_toggle = false;
        
        void Reset() {
            control = mask = status = 0;
            scroll_x = scroll_y = 0;
            vram_address = temp_address = 0;
            vram_data = oam_address = oam_data = 0;
            fine_x = 0;
            write_toggle = false;
        }
    };
    
    /**
     * @brief Frame buffer for rendered output
     */
    class FrameBuffer {
    public:
        FrameBuffer(Core::u32 width, Core::u32 height);
        
        void SetPixel(Core::u32 x, Core::u32 y, const Color& color);
        Color GetPixel(Core::u32 x, Core::u32 y) const;
        
        void Clear(const Color& color = Color(0, 0, 0));
        void Present(); // Signal that frame is ready for display
        
        const Color* GetBuffer() const { return buffer_.data(); }
        Core::u32 GetWidth() const { return width_; }
        Core::u32 GetHeight() const { return height_; }
        bool IsFrameReady() const { return frame_ready_; }
        void MarkFrameProcessed() { frame_ready_ = false; }
        
    private:
        Core::u32 width_, height_;
        std::vector<Color> buffer_;
        bool frame_ready_ = false;
    };
    
    /**
     * @brief Base PPU interface
     */
    class IPPU : public Core::Component {
    public:
        explicit IPPU(const std::string& name, Core::u32 screen_width, Core::u32 screen_height);
        virtual ~IPPU() = default;
        
        // Rendering
        virtual void RenderFrame() = 0;
        virtual void RenderScanline(Core::u16 line) = 0;
        virtual void RenderSprites(Core::u16 line) = 0;
        virtual void RenderBackground(Core::u16 line) = 0;
        
        // Register access
        virtual Core::u8 ReadRegister(Core::Address address) = 0;
        virtual void WriteRegister(Core::Address address, Core::u8 value) = 0;
        
        // VRAM access
        virtual Core::u8 ReadVRAM(Core::Address address) = 0;
        virtual void WriteVRAM(Core::Address address, Core::u8 value) = 0;
        
        // Palette access
        virtual void SetPaletteColor(Core::u8 palette_id, Core::u8 color_index, const Color& color) = 0;
        virtual Color GetPaletteColor(Core::u8 palette_id, Core::u8 color_index) const = 0;
        
        // Frame buffer access
        virtual const FrameBuffer& GetFrameBuffer() const = 0;
        virtual bool IsFrameReady() const = 0;
        virtual void AcknowledgeFrame() = 0;
        
        // Timing and synchronization
        virtual void SetVBlankCallback(std::function<void()> callback) = 0;
        virtual void SetHBlankCallback(std::function<void()> callback) = 0;
        virtual bool IsVBlankActive() const = 0;
        virtual bool IsRenderingEnabled() const = 0;
        
        // Configuration
        virtual void SetScreenDimensions(Core::u32 width, Core::u32 height) = 0;
        virtual std::pair<Core::u32, Core::u32> GetScreenDimensions() const = 0;
        
    protected:
        Core::u32 screen_width_, screen_height_;
        std::unique_ptr<FrameBuffer> frame_buffer_;
        std::unique_ptr<VRAM> vram_;
        std::unique_ptr<Palette> palette_;
        std::unique_ptr<SpriteManager> sprite_manager_;
        PPURegisters registers_;
        
        // Timing
        Core::CycleCount scanline_cycles_ = 0;
        Core::u16 current_scanline_ = 0;
        bool vblank_active_ = false;
        
        // Callbacks
        std::function<void()> vblank_callback_;
        std::function<void()> hblank_callback_;
        
        virtual void UpdateTimings() = 0;
        virtual void ProcessScanline() = 0;
        virtual void EnterVBlank() = 0;
        virtual void ExitVBlank() = 0;
    };
    
    /**
     * @brief Generic PPU implementation
     */
    class GenericPPU : public IPPU {
    public:
        explicit GenericPPU(const std::string& name, Core::u32 screen_width, 
                           Core::u32 screen_height, Core::u32 vram_size);
        
        // Core::Component implementation
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        Core::CycleCount Step(Core::CycleCount cycles) override;
        
        bool SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        size_t GetStateSize() const override;
        
        // IPPU implementation
        void RenderFrame() override;
        void RenderScanline(Core::u16 line) override;
        void RenderSprites(Core::u16 line) override;
        void RenderBackground(Core::u16 line) override;
        
        Core::u8 ReadRegister(Core::Address address) override;
        void WriteRegister(Core::Address address, Core::u8 value) override;
        
        Core::u8 ReadVRAM(Core::Address address) override;
        void WriteVRAM(Core::Address address, Core::u8 value) override;
        
        void SetPaletteColor(Core::u8 palette_id, Core::u8 color_index, const Color& color) override;
        Color GetPaletteColor(Core::u8 palette_id, Core::u8 color_index) const override;
        
        const FrameBuffer& GetFrameBuffer() const override;
        bool IsFrameReady() const override;
        void AcknowledgeFrame() override;
        
        void SetVBlankCallback(std::function<void()> callback) override;
        void SetHBlankCallback(std::function<void()> callback) override;
        bool IsVBlankActive() const override;
        bool IsRenderingEnabled() const override;
        
        void SetScreenDimensions(Core::u32 width, Core::u32 height) override;
        std::pair<Core::u32, Core::u32> GetScreenDimensions() const override;
        
    protected:
        // Timing constants (can be overridden by specific PPU implementations)
        Core::CycleCount cycles_per_scanline_ = 341;
        Core::u16 scanlines_per_frame_ = 262;
        Core::u16 visible_scanlines_ = 240;
        Core::u16 vblank_start_line_ = 241;
        
        void UpdateTimings() override;
        void ProcessScanline() override;
        void EnterVBlank() override;
        void ExitVBlank() override;
        
        // Helper methods for rendering
        Color GetBackgroundPixel(Core::u16 x, Core::u16 y);
        Color GetSpritePixel(Core::u16 x, Core::u16 y, Core::u8& priority);
        Tile GetTileFromPattern(Core::u8 tile_id, Core::Address pattern_table_base);
        void RenderTile(const Tile& tile, Core::u16 screen_x, Core::u16 screen_y, Core::u8 palette_id);
    };
}
