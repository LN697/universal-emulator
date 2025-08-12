#pragma once

#include "core/types.hpp"
#include "core/component.hpp"
#include <vector>
#include <array>
#include <memory>
#include <functional>

namespace Emulator::APU {
    /**
     * @brief Audio sample format
     */
    struct AudioSample {
        Core::s16 left;
        Core::s16 right;
        
        AudioSample() : left(0), right(0) {}
        AudioSample(Core::s16 l, Core::s16 r) : left(l), right(r) {}
        
        AudioSample operator+(const AudioSample& other) const {
            return AudioSample(left + other.left, right + other.right);
        }
        
        AudioSample operator*(Core::f32 factor) const {
            return AudioSample(
                static_cast<Core::s16>(left * factor),
                static_cast<Core::s16>(right * factor)
            );
        }
    };
    
    /**
     * @brief Waveform generators
     */
    enum class WaveformType : Core::u8 {
        SINE,
        SQUARE,
        TRIANGLE,
        SAWTOOTH,
        NOISE,
        CUSTOM
    };
    
    /**
     * @brief Envelope generator for ADSR
     */
    class Envelope {
    public:
        enum class Phase : Core::u8 {
            ATTACK,
            DECAY,
            SUSTAIN,
            RELEASE,
            OFF
        };
        
        Envelope();
        
        void SetADSR(Core::f32 attack, Core::f32 decay, Core::f32 sustain, Core::f32 release);
        void Trigger();
        void Release();
        void Reset();
        
        Core::f32 Process(Core::f32 sample_rate);
        Phase GetPhase() const { return phase_; }
        Core::f32 GetLevel() const { return level_; }
        
    private:
        Phase phase_ = Phase::OFF;
        Core::f32 level_ = 0.0f;
        Core::f32 attack_rate_ = 0.01f;
        Core::f32 decay_rate_ = 0.01f;
        Core::f32 sustain_level_ = 0.7f;
        Core::f32 release_rate_ = 0.01f;
    };
    
    /**
     * @brief Low-frequency oscillator
     */
    class LFO {
    public:
        LFO();
        
        void SetFrequency(Core::f32 frequency) { frequency_ = frequency; }
        void SetWaveform(WaveformType waveform) { waveform_ = waveform; }
        void SetDepth(Core::f32 depth) { depth_ = depth; }
        
        Core::f32 Process(Core::f32 sample_rate);
        void Reset() { phase_ = 0.0f; }
        
    private:
        WaveformType waveform_ = WaveformType::SINE;
        Core::f32 frequency_ = 5.0f;
        Core::f32 depth_ = 1.0f;
        Core::f32 phase_ = 0.0f;
        
        Core::f32 GenerateWaveform(Core::f32 phase);
    };
    
    /**
     * @brief Basic oscillator
     */
    class Oscillator {
    public:
        Oscillator();
        
        void SetFrequency(Core::f32 frequency) { frequency_ = frequency; }
        void SetWaveform(WaveformType waveform) { waveform_ = waveform; }
        void SetAmplitude(Core::f32 amplitude) { amplitude_ = amplitude; }
        void SetPulseWidth(Core::f32 pulse_width) { pulse_width_ = pulse_width; }
        
        Core::f32 Process(Core::f32 sample_rate);
        void Reset() { phase_ = 0.0f; }
        
        // For noise generator
        void SetNoiseType(bool white_noise) { white_noise_ = white_noise; }
        
    private:
        WaveformType waveform_ = WaveformType::SQUARE;
        Core::f32 frequency_ = 440.0f;
        Core::f32 amplitude_ = 1.0f;
        Core::f32 pulse_width_ = 0.5f;
        Core::f32 phase_ = 0.0f;
        
        // Noise generator state
        Core::u32 noise_shift_register_ = 1;
        bool white_noise_ = true;
        
        Core::f32 GenerateWaveform(Core::f32 phase);
        Core::f32 GenerateNoise();
    };
    
    /**
     * @brief Audio channel base class
     */
    class AudioChannel {
    public:
        explicit AudioChannel(const std::string& name);
        virtual ~AudioChannel() = default;
        
        virtual void Reset() = 0;
        virtual AudioSample Process(Core::f32 sample_rate) = 0;
        virtual void WriteRegister(Core::u8 address, Core::u8 value) = 0;
        virtual Core::u8 ReadRegister(Core::u8 address) const = 0;
        
        void SetEnabled(bool enabled) { enabled_ = enabled; }
        bool IsEnabled() const { return enabled_; }
        
        void SetVolume(Core::f32 volume) { volume_ = volume; }
        Core::f32 GetVolume() const { return volume_; }
        
        void SetPanning(Core::f32 panning) { panning_ = panning; }
        Core::f32 GetPanning() const { return panning_; }
        
        const std::string& GetName() const { return name_; }
        
    protected:
        std::string name_;
        bool enabled_ = true;
        Core::f32 volume_ = 1.0f;
        Core::f32 panning_ = 0.0f; // -1.0 = left, 0.0 = center, 1.0 = right
    };
    
    /**
     * @brief Square wave channel (typical for pulse channels)
     */
    class SquareChannel : public AudioChannel {
    public:
        explicit SquareChannel(const std::string& name);
        
        void Reset() override;
        AudioSample Process(Core::f32 sample_rate) override;
        void WriteRegister(Core::u8 address, Core::u8 value) override;
        Core::u8 ReadRegister(Core::u8 address) const override;
        
        void SetFrequency(Core::u16 frequency);
        void SetDutyCycle(Core::u8 duty);
        void TriggerNote();
        void ReleaseNote();
        
    private:
        Oscillator oscillator_;
        Envelope envelope_;
        LFO vibrato_;
        
        Core::u16 frequency_register_ = 0;
        Core::u8 duty_cycle_ = 0;
        Core::u8 length_counter_ = 0;
        bool length_counter_enabled_ = false;
        bool envelope_enabled_ = false;
        
        void UpdateFrequency();
        void UpdateDutyCycle();
    };
    
    /**
     * @brief Triangle wave channel
     */
    class TriangleChannel : public AudioChannel {
    public:
        explicit TriangleChannel(const std::string& name);
        
        void Reset() override;
        AudioSample Process(Core::f32 sample_rate) override;
        void WriteRegister(Core::u8 address, Core::u8 value) override;
        Core::u8 ReadRegister(Core::u8 address) const override;
        
        void SetFrequency(Core::u16 frequency);
        void SetLinearCounter(Core::u8 counter);
        
    private:
        Oscillator oscillator_;
        
        Core::u16 frequency_register_ = 0;
        Core::u8 linear_counter_ = 0;
        Core::u8 length_counter_ = 0;
        bool length_counter_enabled_ = false;
        bool linear_counter_enabled_ = false;
        
        void UpdateFrequency();
    };
    
    /**
     * @brief Noise channel
     */
    class NoiseChannel : public AudioChannel {
    public:
        explicit NoiseChannel(const std::string& name);
        
        void Reset() override;
        AudioSample Process(Core::f32 sample_rate) override;
        void WriteRegister(Core::u8 address, Core::u8 value) override;
        Core::u8 ReadRegister(Core::u8 address) const override;
        
        void SetNoisePeriod(Core::u8 period);
        void SetNoiseMode(bool mode);
        
    private:
        Oscillator oscillator_;
        Envelope envelope_;
        
        Core::u8 noise_period_ = 0;
        bool mode_flag_ = false; // false = tone, true = noise
        Core::u8 length_counter_ = 0;
        bool length_counter_enabled_ = false;
        
        static const std::array<Core::u16, 16> noise_period_table_;
    };
    
    /**
     * @brief DMC (Delta Modulation Channel) for sample playback
     */
    class DMCChannel : public AudioChannel {
    public:
        explicit DMCChannel(const std::string& name);
        
        void Reset() override;
        AudioSample Process(Core::f32 sample_rate) override;
        void WriteRegister(Core::u8 address, Core::u8 value) override;
        Core::u8 ReadRegister(Core::u8 address) const override;
        
        void LoadSample(Core::Address address, Core::u16 length);
        void SetSampleRate(Core::u8 rate_index);
        
    private:
        Core::u8 output_level_ = 0;
        Core::u8 sample_buffer_ = 0;
        Core::u8 shift_register_ = 0;
        Core::u8 bits_remaining_ = 0;
        
        Core::Address sample_address_ = 0;
        Core::u16 sample_length_ = 0;
        Core::Address current_address_ = 0;
        Core::u16 bytes_remaining_ = 0;
        
        Core::u8 rate_index_ = 0;
        Core::u16 timer_period_ = 0;
        Core::u16 timer_counter_ = 0;
        
        bool irq_enabled_ = false;
        bool loop_flag_ = false;
        bool silence_flag_ = true;
        
        static const std::array<Core::u16, 16> rate_table_;
        
        void ClockTimer();
        void LoadNextSample();
    };
    
    /**
     * @brief Audio mixer
     */
    class AudioMixer {
    public:
        AudioMixer();
        
        void AddChannel(std::shared_ptr<AudioChannel> channel);
        void RemoveChannel(const std::string& name);
        AudioSample Mix(Core::f32 sample_rate);
        
        void SetMasterVolume(Core::f32 volume) { master_volume_ = volume; }
        Core::f32 GetMasterVolume() const { return master_volume_; }
        
        void SetChannelVolume(const std::string& name, Core::f32 volume);
        void SetChannelEnabled(const std::string& name, bool enabled);
        
        void Reset();
        
    private:
        std::vector<std::shared_ptr<AudioChannel>> channels_;
        Core::f32 master_volume_ = 1.0f;
        
        AudioSample ApplyPanning(const AudioSample& sample, Core::f32 panning) const;
    };
    
    /**
     * @brief Base APU interface
     */
    class IAPU : public Core::Component {
    public:
        explicit IAPU(const std::string& name, Core::f32 sample_rate = 44100.0f);
        virtual ~IAPU() = default;
        
        // Register access
        virtual Core::u8 ReadRegister(Core::Address address) = 0;
        virtual void WriteRegister(Core::Address address, Core::u8 value) = 0;
        
        // Audio generation
        virtual AudioSample GenerateSample() = 0;
        virtual void SetSampleRate(Core::f32 sample_rate) = 0;
        virtual Core::f32 GetSampleRate() const = 0;
        
        // Channel management
        virtual void SetChannelEnabled(Core::u8 channel, bool enabled) = 0;
        virtual bool IsChannelEnabled(Core::u8 channel) const = 0;
        virtual void SetMasterVolume(Core::f32 volume) = 0;
        virtual Core::f32 GetMasterVolume() const = 0;
        
        // IRQ support
        virtual void SetIRQCallback(std::function<void()> callback) = 0;
        virtual bool HasPendingIRQ() const = 0;
        virtual void ClearIRQ() = 0;
        
        // Buffer management
        virtual void SetBufferCallback(std::function<void(const AudioSample*, Core::u32)> callback) = 0;
        virtual void FlushBuffer() = 0;
        
    protected:
        Core::f32 sample_rate_;
        std::unique_ptr<AudioMixer> mixer_;
        std::function<void()> irq_callback_;
        std::function<void(const AudioSample*, Core::u32)> buffer_callback_;
        
        // Audio buffer
        std::vector<AudioSample> audio_buffer_;
        Core::u32 buffer_size_ = 1024;
        Core::u32 buffer_position_ = 0;
        
        void BufferSample(const AudioSample& sample);
    };
    
    /**
     * @brief Generic APU implementation
     */
    class GenericAPU : public IAPU {
    public:
        explicit GenericAPU(const std::string& name, Core::f32 sample_rate = 44100.0f);
        
        // Core::Component implementation
        bool Initialize() override;
        void Reset() override;
        void Shutdown() override;
        Core::CycleCount Step(Core::CycleCount cycles) override;
        
        bool SaveState(std::vector<Core::u8>& state) const override;
        bool LoadState(const std::vector<Core::u8>& state) override;
        size_t GetStateSize() const override;
        
        // IAPU implementation
        Core::u8 ReadRegister(Core::Address address) override;
        void WriteRegister(Core::Address address, Core::u8 value) override;
        
        AudioSample GenerateSample() override;
        void SetSampleRate(Core::f32 sample_rate) override;
        Core::f32 GetSampleRate() const override { return sample_rate_; }
        
        void SetChannelEnabled(Core::u8 channel, bool enabled) override;
        bool IsChannelEnabled(Core::u8 channel) const override;
        void SetMasterVolume(Core::f32 volume) override;
        Core::f32 GetMasterVolume() const override;
        
        void SetIRQCallback(std::function<void()> callback) override;
        bool HasPendingIRQ() const override { return irq_pending_; }
        void ClearIRQ() override { irq_pending_ = false; }
        
        void SetBufferCallback(std::function<void(const AudioSample*, Core::u32)> callback) override;
        void FlushBuffer() override;
        
    protected:
        // Standard channels (can be overridden by specific APU implementations)
        std::shared_ptr<SquareChannel> square1_;
        std::shared_ptr<SquareChannel> square2_;
        std::shared_ptr<TriangleChannel> triangle_;
        std::shared_ptr<NoiseChannel> noise_;
        std::shared_ptr<DMCChannel> dmc_;
        
        // Frame counter and timing
        Core::u16 frame_counter_ = 0;
        Core::u8 frame_counter_mode_ = 0; // 0 = 4-step, 1 = 5-step
        bool frame_irq_enabled_ = false;
        bool irq_pending_ = false;
        
        // Sample timing
        Core::f64 cycles_per_sample_;
        Core::f64 cycle_accumulator_ = 0.0;
        
        virtual void StepFrameCounter();
        virtual void ClockLengthCounters();
        virtual void ClockEnvelopes();
        virtual void ClockSweeps();
        virtual void UpdateSampleTiming();
    };
}
