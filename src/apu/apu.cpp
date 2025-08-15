#include "apu/apu.hpp"
#include <cmath>
#include <algorithm>

namespace Emulator::APU {

// Envelope Implementation
Envelope::Envelope() : phase_(Phase::OFF), level_(0.0f), attack_rate_(0.01f), 
                      decay_rate_(0.01f), sustain_level_(0.7f), release_rate_(0.01f) {}

void Envelope::SetADSR(Core::f32 attack, Core::f32 decay, Core::f32 sustain, Core::f32 release) {
    attack_rate_ = attack > 0.0f ? 1.0f / attack : 1000.0f;
    decay_rate_ = decay > 0.0f ? 1.0f / decay : 1000.0f;
    sustain_level_ = std::clamp(sustain, 0.0f, 1.0f);
    release_rate_ = release > 0.0f ? 1.0f / release : 1000.0f;
}

void Envelope::Trigger() {
    phase_ = Phase::ATTACK;
    level_ = 0.0f;
}

void Envelope::Release() {
    if (phase_ != Phase::OFF) {
        phase_ = Phase::RELEASE;
    }
}

void Envelope::Reset() {
    phase_ = Phase::OFF;
    level_ = 0.0f;
}

Core::f32 Envelope::Process(Core::f32 sample_rate) {
    const Core::f32 dt = 1.0f / sample_rate;
    
    switch (phase_) {
        case Phase::ATTACK:
            level_ += attack_rate_ * dt;
            if (level_ >= 1.0f) {
                level_ = 1.0f;
                phase_ = Phase::DECAY;
            }
            break;
            
        case Phase::DECAY:
            level_ -= decay_rate_ * dt;
            if (level_ <= sustain_level_) {
                level_ = sustain_level_;
                phase_ = Phase::SUSTAIN;
            }
            break;
            
        case Phase::SUSTAIN:
            level_ = sustain_level_;
            break;
            
        case Phase::RELEASE:
            level_ -= release_rate_ * dt;
            if (level_ <= 0.0f) {
                level_ = 0.0f;
                phase_ = Phase::OFF;
            }
            break;
            
        case Phase::OFF:
        default:
            level_ = 0.0f;
            break;
    }
    
    return level_;
}

// Oscillator Implementation
Oscillator::Oscillator() : waveform_(WaveformType::SQUARE), frequency_(440.0f),
                           amplitude_(1.0f), pulse_width_(0.5f), phase_(0.0f),
                           noise_shift_register_(1), white_noise_(true) {}

Core::f32 Oscillator::Process(Core::f32 sample_rate) {
    const Core::f32 phase_delta = frequency_ / sample_rate;
    
    Core::f32 output;
    if (waveform_ == WaveformType::NOISE) {
        output = GenerateNoise();
    } else {
        output = GenerateWaveform(phase_);
    }
    
    phase_ += phase_delta;
    if (phase_ >= 1.0f) {
        phase_ -= 1.0f;
    }
    
    return output * amplitude_;
}

Core::f32 Oscillator::GenerateWaveform(Core::f32 phase) {
    constexpr Core::f32 PI = 3.14159265359f;
    constexpr Core::f32 TWO_PI = 2.0f * PI;
    
    switch (waveform_) {
        case WaveformType::SINE:
            return std::sin(TWO_PI * phase);
            
        case WaveformType::SQUARE:
            return (phase < pulse_width_) ? 1.0f : -1.0f;
            
        case WaveformType::TRIANGLE:
            if (phase < 0.5f) {
                return 4.0f * phase - 1.0f;
            } else {
                return 3.0f - 4.0f * phase;
            }
            
        case WaveformType::SAWTOOTH:
            return 2.0f * phase - 1.0f;
            
        default:
            return 0.0f;
    }
}

Core::f32 Oscillator::GenerateNoise() {
    Core::u32 feedback;
    if (white_noise_) {
        feedback = (noise_shift_register_ >> 1) ^ (noise_shift_register_ >> 6);
    } else {
        feedback = (noise_shift_register_ >> 1) ^ (noise_shift_register_ >> 8);
    }
    
    noise_shift_register_ = (noise_shift_register_ >> 1) | (feedback << 14);
    
    return (noise_shift_register_ & 1) ? 1.0f : -1.0f;
}

// AudioChannel Implementation
AudioChannel::AudioChannel(const std::string& name) 
    : name_(name), enabled_(true), volume_(1.0f), panning_(0.0f) {}

} // namespace Emulator::APU
