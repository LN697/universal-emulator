#include "apu/apu.hpp"
#include <algorithm>
#include <cmath>

namespace Emulator::APU {

    //==============================================
    // IAPU Base Implementation
    //==============================================
    
    IAPU::IAPU(const std::string& name, Core::f32 sample_rate) 
        : Core::Component(name), sample_rate_(sample_rate), master_volume_(1.0f), 
          frame_counter_(0), irq_callback_(nullptr) {
        channels_enabled_.fill(true);
        audio_buffer_.reserve(4096);
    }

    //==============================================
    // GenericAPU Implementation
    //==============================================
    
    GenericAPU::GenericAPU(const std::string& name, Core::f32 sample_rate)
        : IAPU(name, sample_rate), cycles_per_sample_(0), cycle_accumulator_(0) {
        UpdateSampleTiming();
        
        // Initialize channels with simple audio channels
        for (size_t i = 0; i < channels_.size(); ++i) {
            channels_[i] = std::make_unique<SimpleAudioChannel>("Channel" + std::to_string(i));
        }
    }

    bool GenericAPU::Initialize() {
        Reset();
        return true;
    }

    void GenericAPU::Reset() {
        master_volume_ = 1.0f;
        frame_counter_ = 0;
        cycle_accumulator_ = 0;
        channels_enabled_.fill(true);
        audio_buffer_.clear();
        
        // Reset all audio channels
        for (auto& channel : channels_) {
            if (channel) {
                channel->Reset();
            }
        }
    }

    void GenericAPU::Shutdown() {
        audio_buffer_.clear();
        buffer_callback_ = nullptr;
        irq_callback_ = nullptr;
        
        for (auto& channel : channels_) {
            channel.reset();
        }
    }

    Core::CycleCount GenericAPU::Step(Core::CycleCount cycles) {
        cycle_accumulator_ += cycles;
        
        // Generate samples at correct rate
        while (cycle_accumulator_ >= cycles_per_sample_) {
            cycle_accumulator_ -= cycles_per_sample_;
            
            AudioSample sample = GenerateSample();
            audio_buffer_.push_back(sample);
            
            // Flush buffer if it gets too large
            if (audio_buffer_.size() >= 1024) {
                FlushBuffer();
            }
        }
        
        // Step frame counter every 4 cycles (simulated)
        if ((frame_counter_ % 4) == 0) {
            StepFrameCounter();
        }
        frame_counter_ += cycles;
        
        return cycles;
    }

    bool GenericAPU::SaveState(std::vector<Core::u8>& state) const {
        state.clear();
        state.reserve(GetStateSize());
        
        // Save master volume
        const auto* vol_ptr = reinterpret_cast<const Core::u8*>(&master_volume_);
        state.insert(state.end(), vol_ptr, vol_ptr + sizeof(master_volume_));
        
        // Save frame counter
        const auto* frame_ptr = reinterpret_cast<const Core::u8*>(&frame_counter_);
        state.insert(state.end(), frame_ptr, frame_ptr + sizeof(frame_counter_));
        
        // Save channel enabled states
        state.insert(state.end(), channels_enabled_.begin(), channels_enabled_.end());
        
        // Save channel states
        for (const auto& channel : channels_) {
            if (channel) {
                std::vector<Core::u8> channel_state;
                channel->SaveState(channel_state);
                
                // Store channel state size first
                Core::u32 size = static_cast<Core::u32>(channel_state.size());
                const auto* size_ptr = reinterpret_cast<const Core::u8*>(&size);
                state.insert(state.end(), size_ptr, size_ptr + sizeof(size));
                
                // Then store channel state
                state.insert(state.end(), channel_state.begin(), channel_state.end());
            }
        }
        
        return true;
    }

    bool GenericAPU::LoadState(const std::vector<Core::u8>& state) {
        if (state.size() < sizeof(master_volume_) + sizeof(frame_counter_) + channels_enabled_.size()) {
            return false;
        }
        
        size_t offset = 0;
        
        // Load master volume
        master_volume_ = *reinterpret_cast<const Core::f32*>(state.data() + offset);
        offset += sizeof(master_volume_);
        
        // Load frame counter
        frame_counter_ = *reinterpret_cast<const Core::u64*>(state.data() + offset);
        offset += sizeof(frame_counter_);
        
        // Load channel enabled states
        std::copy(state.begin() + offset, state.begin() + offset + channels_enabled_.size(),
                  channels_enabled_.begin());
        offset += channels_enabled_.size();
        
        // Load channel states
        for (auto& channel : channels_) {
            if (channel && offset + sizeof(Core::u32) <= state.size()) {
                Core::u32 size = *reinterpret_cast<const Core::u32*>(state.data() + offset);
                offset += sizeof(size);
                
                if (offset + size <= state.size()) {
                    std::vector<Core::u8> channel_state(state.begin() + offset, 
                                                       state.begin() + offset + size);
                    channel->LoadState(channel_state);
                    offset += size;
                }
            }
        }
        
        return true;
    }

    size_t GenericAPU::GetStateSize() const {
        size_t total_size = sizeof(master_volume_) + sizeof(frame_counter_) + channels_enabled_.size();
        
        for (const auto& channel : channels_) {
            if (channel) {
                total_size += sizeof(Core::u32); // size field
                total_size += channel->GetStateSize();
            }
        }
        
        return total_size;
    }

    Core::u8 GenericAPU::ReadRegister(Core::Address address) {
        // APU registers are typically in range 0x4000-0x4017 for NES
        // GameBoy APU registers are in range 0xFF10-0xFF3F
        
        if (address >= 0x4000 && address <= 0x4017) {
            // NES APU register read
            Core::u8 channel = (address - 0x4000) / 4;
            Core::u8 reg_offset = (address - 0x4000) % 4;
            
            if (channel < channels_.size() && channels_[channel]) {
                return channels_[channel]->ReadRegister(reg_offset);
            }
        }
        
        return 0x00;
    }

    void GenericAPU::WriteRegister(Core::Address address, Core::u8 value) {
        if (address >= 0x4000 && address <= 0x4017) {
            // NES APU register write
            Core::u8 channel = (address - 0x4000) / 4;
            Core::u8 reg_offset = (address - 0x4000) % 4;
            
            if (channel < channels_.size() && channels_[channel]) {
                channels_[channel]->WriteRegister(reg_offset, value);
            }
        } else if (address == 0x4015) {
            // Channel enable register
            for (size_t i = 0; i < channels_enabled_.size() && i < 5; ++i) {
                channels_enabled_[i] = (value & (1 << i)) != 0;
            }
        } else if (address == 0x4017) {
            // Frame counter control
            // Bit 7: Mode (0 = 4-step, 1 = 5-step)
            // Bit 6: IRQ disable
            if (value & 0x40) {
                // Disable IRQ
                irq_callback_ = nullptr;
            }
        }
    }

    AudioSample GenericAPU::GenerateSample() {
        AudioSample final_sample(0, 0);
        
        // Mix all enabled channels
        for (size_t i = 0; i < channels_.size(); ++i) {
            if (channels_enabled_[i] && channels_[i]) {
                AudioSample channel_sample = channels_[i]->GenerateSample();
                final_sample = final_sample + (channel_sample * (1.0f / channels_.size()));
            }
        }
        
        // Apply master volume
        final_sample = final_sample * master_volume_;
        
        // Clamp to 16-bit range
        final_sample.left = std::clamp(final_sample.left, 
                                      static_cast<Core::s16>(-32768), 
                                      static_cast<Core::s16>(32767));
        final_sample.right = std::clamp(final_sample.right, 
                                       static_cast<Core::s16>(-32768), 
                                       static_cast<Core::s16>(32767));
        
        return final_sample;
    }

    void GenericAPU::SetSampleRate(Core::f32 rate) {
        sample_rate_ = rate;
        UpdateSampleTiming();
    }

    void GenericAPU::SetChannelEnabled(Core::u8 channel, bool enabled) {
        if (channel < channels_enabled_.size()) {
            channels_enabled_[channel] = enabled;
            
            if (!enabled && channel < channels_.size() && channels_[channel]) {
                channels_[channel]->Reset();
            }
        }
    }

    bool GenericAPU::IsChannelEnabled(Core::u8 channel) const {
        return channel < channels_enabled_.size() ? channels_enabled_[channel] : false;
    }

    void GenericAPU::SetMasterVolume(Core::f32 volume) {
        master_volume_ = std::clamp(volume, 0.0f, 2.0f);
    }

    Core::f32 GenericAPU::GetMasterVolume() const {
        return master_volume_;
    }

    void GenericAPU::SetIRQCallback(std::function<void()> callback) {
        irq_callback_ = callback;
    }

    void GenericAPU::SetBufferCallback(std::function<void(const AudioSample*, Core::u32)> callback) {
        buffer_callback_ = callback;
    }

    void GenericAPU::FlushBuffer() {
        if (buffer_callback_ && !audio_buffer_.empty()) {
            buffer_callback_(audio_buffer_.data(), static_cast<Core::u32>(audio_buffer_.size()));
            audio_buffer_.clear();
        }
    }

    void GenericAPU::StepFrameCounter() {
        // Frame counter steps every ~240Hz (60Hz * 4)
        static Core::u32 frame_step = 0;
        frame_step++;
        
        // Quarter frame (240Hz)
        if ((frame_step % 1) == 0) {
            ClockEnvelopes();
        }
        
        // Half frame (120Hz)
        if ((frame_step % 2) == 0) {
            ClockLengthCounters();
            ClockSweeps();
        }
        
        // Frame IRQ (60Hz)
        if ((frame_step % 4) == 0 && irq_callback_) {
            irq_callback_();
        }
    }

    void GenericAPU::ClockLengthCounters() {
        for (auto& channel : channels_) {
            if (channel) {
                channel->ClockLengthCounter();
            }
        }
    }

    void GenericAPU::ClockEnvelopes() {
        for (auto& channel : channels_) {
            if (channel) {
                channel->ClockEnvelope();
            }
        }
    }

    void GenericAPU::ClockSweeps() {
        for (auto& channel : channels_) {
            if (channel) {
                channel->ClockSweep();
            }
        }
    }

    void GenericAPU::UpdateSampleTiming() {
        if (sample_rate_ > 0) {
            // Assuming CPU runs at ~1.79MHz (NES NTSC)
            const Core::f32 cpu_frequency = 1789773.0f;
            cycles_per_sample_ = static_cast<Core::u32>(cpu_frequency / sample_rate_);
        } else {
            cycles_per_sample_ = 40; // Default fallback
        }
    }

    //==============================================
    // AudioChannel Implementation
    //==============================================
    
    class SimpleAudioChannel : public AudioChannel {
    public:
        explicit SimpleAudioChannel(const std::string& name) : name_(name) {}
        
        void Reset() override {
            frequency_ = 440.0f;
            phase_ = 0.0f;
            volume_ = 1.0f;
            enabled_ = true;
        }
        
        AudioSample GenerateSample() {
            if (!enabled_) {
                return AudioSample(0, 0);
            }
            
            // Simple square wave generation
            Core::f32 sample_value = (phase_ < 0.5f) ? volume_ * 8192.0f : -volume_ * 8192.0f;
            
            // Update phase
            phase_ += frequency_ / 44100.0f; // Assuming 44.1kHz sample rate
            if (phase_ >= 1.0f) {
                phase_ -= 1.0f;
            }
            
            Core::s16 sample = static_cast<Core::s16>(sample_value);
            return AudioSample(sample, sample);
        }
        
        void WriteRegister(Core::u8 address, Core::u8 value) {
            switch (address) {
                case 0: // Frequency low
                    frequency_register_ = (frequency_register_ & 0xFF00) | value;
                    UpdateFrequency();
                    break;
                case 1: // Frequency high
                    frequency_register_ = (frequency_register_ & 0x00FF) | (static_cast<Core::u16>(value) << 8);
                    UpdateFrequency();
                    break;
                case 2: // Volume/duty
                    volume_ = (value & 0x0F) / 15.0f;
                    break;
                case 3: // Control
                    enabled_ = (value & 0x80) != 0;
                    break;
            }
        }
        
        Core::u8 ReadRegister(Core::u8 address) const {
            switch (address) {
                case 0: return static_cast<Core::u8>(frequency_register_ & 0xFF);
                case 1: return static_cast<Core::u8>(frequency_register_ >> 8);
                case 2: return static_cast<Core::u8>(volume_ * 15.0f);
                case 3: return enabled_ ? 0x80 : 0x00;
                default: return 0x00;
            }
        }
        
        bool SaveState(std::vector<Core::u8>& state) const {
            state.clear();
            state.reserve(sizeof(frequency_) + sizeof(phase_) + sizeof(volume_) + sizeof(enabled_));
            
            const auto* freq_ptr = reinterpret_cast<const Core::u8*>(&frequency_);
            state.insert(state.end(), freq_ptr, freq_ptr + sizeof(frequency_));
            
            const auto* phase_ptr = reinterpret_cast<const Core::u8*>(&phase_);
            state.insert(state.end(), phase_ptr, phase_ptr + sizeof(phase_));
            
            const auto* vol_ptr = reinterpret_cast<const Core::u8*>(&volume_);
            state.insert(state.end(), vol_ptr, vol_ptr + sizeof(volume_));
            
            state.push_back(enabled_ ? 1 : 0);
            
            return true;
        }
        
        bool LoadState(const std::vector<Core::u8>& state) {
            if (state.size() < sizeof(frequency_) + sizeof(phase_) + sizeof(volume_) + 1) {
                return false;
            }
            
            size_t offset = 0;
            frequency_ = *reinterpret_cast<const Core::f32*>(state.data() + offset);
            offset += sizeof(frequency_);
            
            phase_ = *reinterpret_cast<const Core::f32*>(state.data() + offset);
            offset += sizeof(phase_);
            
            volume_ = *reinterpret_cast<const Core::f32*>(state.data() + offset);
            offset += sizeof(volume_);
            
            enabled_ = state[offset] != 0;
            
            return true;
        }
        
        size_t GetStateSize() const {
            return sizeof(frequency_) + sizeof(phase_) + sizeof(volume_) + 1;
        }
        
        void ClockLengthCounter() {
            // Simple length counter implementation
        }
        
        void ClockEnvelope() {
            // Simple envelope implementation
        }
        
        void ClockSweep() {
            // Simple sweep implementation
        }
        
    private:
        std::string name_;
        Core::f32 frequency_ = 440.0f;
        Core::f32 phase_ = 0.0f;
        Core::f32 volume_ = 1.0f;
        bool enabled_ = true;
        Core::u16 frequency_register_ = 0;
        
        void UpdateFrequency() {
            if (frequency_register_ > 0) {
                // Convert register value to frequency (simplified)
                frequency_ = 1789773.0f / (16.0f * (frequency_register_ + 1));
            }
        }
    };

} // namespace Emulator::APU
