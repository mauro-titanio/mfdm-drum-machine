#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace volt10::dsp
{

inline constexpr float kPi    = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf(float v, float lo, float hi) noexcept
{
    return std::max(lo, std::min(hi, v));
}

inline float expMap(float norm, float minVal, float maxVal) noexcept
{
    norm = clampf(norm, 0.0f, 1.0f);
    return minVal * std::pow(maxVal / minVal, norm);
}

// Per-sample exponential decay multiplier for reaching -60 dB (0.001) in timeSec
inline float expDecayCoeff(float timeSec, float sampleRate) noexcept
{
    const float samples = std::max(1.0f, timeSec * sampleRate);
    return std::exp(-6.907755278982137f / samples);
}

inline float softClip(float x) noexcept
{
    // Fast smooth tanh approximation with exact unity gain near 0
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline void equalPowerPan(float pan, float& gainL, float& gainR) noexcept
{
    const float p = clampf(pan, -1.0f, 1.0f);
    const float angle = (p + 1.0f) * (kPi * 0.25f);
    gainL = std::cos(angle);
    gainR = std::sin(angle);
}

// Fast RT-safe xorshift32 PRNG
class FastRandom
{
public:
    explicit FastRandom(uint32_t seed = 0x9E3779B9u) noexcept : state(seed ? seed : 1u) {}

    void seed(uint32_t s) noexcept { state = s ? s : 1u; }

    uint32_t nextU32() noexcept
    {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    // Returns uniform float in [-1.0, 1.0]
    float nextBipolar() noexcept
    {
        const float u = static_cast<float>(nextU32() & 0x00FFFFFFu) * (1.0f / 8388608.0f);
        return u - 1.0f;
    }

    // Returns uniform float in [0.0, 1.0)
    float nextUnipolar() noexcept
    {
        return static_cast<float>(nextU32() & 0x00FFFFFFu) * (1.0f / 16777216.0f);
    }

private:
    uint32_t state;
};

// 24-bit Galois LFSR with variable clock frequency for white noise -> 8-bit crunchy bitstream
class LfsrNoise
{
public:
    void reset(uint32_t seed = 0xACE1u) noexcept
    {
        reg = seed ? seed : 0xACE1u;
        phase = 0.0f;
        currentOut = 1.0f;
    }

    // clockRatio in (0.0, 1.0]: 1.0 clocks every sample (white noise), lower values create stepped retro noise
    float process(float clockRatio) noexcept
    {
        const float inc = clampf(clockRatio, 0.005f, 1.0f);
        phase += inc;
        if (phase >= 1.0f)
        {
            phase -= 1.0f;
            const uint32_t lsb = reg & 1u;
            reg >>= 1;
            if (lsb)
                reg ^= 0xE10000u; // maximal-length 24-bit polynomial
            currentOut = lsb ? 1.0f : -1.0f;
        }
        return currentOut;
    }

private:
    uint32_t reg = 0xACE1u;
    float phase = 0.0f;
    float currentOut = 1.0f;
};

class DcBlocker
{
public:
    void prepare(float sampleRate, float cutoffHz = 15.0f) noexcept
    {
        const float w = kTwoPi * cutoffHz / std::max(1.0f, sampleRate);
        r = clampf(1.0f - w, 0.90f, 0.9999f);
        reset();
    }

    void reset() noexcept { x1 = 0.0f; y1 = 0.0f; }

    float process(float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }

private:
    float r = 0.998f;
    float x1 = 0.0f;
    float y1 = 0.0f;
};

class OnePoleLP
{
public:
    void reset() noexcept { z = 0.0f; }

    void setCutoff(float freqHz, float sampleRate) noexcept
    {
        const float fc = clampf(freqHz, 10.0f, sampleRate * 0.45f);
        coeff = 1.0f - std::exp(-kTwoPi * fc / sampleRate);
    }

    float process(float x) noexcept
    {
        z += coeff * (x - z);
        return z;
    }

private:
    float coeff = 0.5f;
    float z = 0.0f;
};

// Topology-Preserving Transform (TPT) 12 dB/oct State Variable Filter
// Supports LP / BP / HP outputs and stable soft-clipped self-oscillation
class TptSvf
{
public:
    struct Outputs
    {
        float lp = 0.0f;
        float bp = 0.0f;
        float hp = 0.0f;
    };

    void reset() noexcept
    {
        ic1eq = 0.0f;
        ic2eq = 0.0f;
    }

    // Set cutoff and Q. For Q >= 50, enters smooth self-oscillation (negative damping stabilized by softClip).
    void setParams(float cutoffHz, float q, float sampleRate) noexcept
    {
        const float fc = clampf(cutoffHz, 20.0f, sampleRate * 0.44f);
        g = std::tan(kPi * fc / sampleRate);
        if (q >= 50.0f)
            k = -0.045f;
        else
            k = 1.0f / std::max(0.5f, q);
        const float denom = 1.0f + g * (g + k);
        a1 = 1.0f / std::max(0.05f, denom);
        a2 = g * a1;
        a3 = g * a2;
    }

    Outputs process(float v0, bool nonlinearFeedback = true) noexcept
    {
        const float v3 = v0 - ic2eq;
        float v1 = a1 * ic1eq + a2 * v3;
        const float v2 = ic2eq + a2 * ic1eq + a3 * v3;

        if (nonlinearFeedback)
            v1 = softClip(v1 * 0.9f) * (1.0f / 0.9f);

        ic1eq = clampf(2.0f * v1 - ic1eq, -2.5f, 2.5f);
        ic2eq = clampf(2.0f * v2 - ic2eq, -2.5f, 2.5f);

        const float hp = v0 - std::max(0.0f, k) * v1 - v2;
        return { v2, v1, hp };
    }

private:
    float g = 0.1f, k = 1.0f;
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    float ic1eq = 0.0f, ic2eq = 0.0f;
};

// Bridged-T / Twin-T Damped Sine Resonator (2-pole impulse-excited resonant circuit)
class BridgedTResonator
{
public:
    void prepare(float sr) noexcept
    {
        sampleRate = std::max(1.0f, sr);
        reset();
    }

    void reset() noexcept
    {
        y1 = 0.0f;
        y2 = 0.0f;
        pitchEnv = 0.0f;
        active = false;
    }

    void trigger(float impulseGain, float pitchDropAmt = 0.0f) noexcept
    {
        // Inject crisp asymmetric impulse into resonator state
        y1 += impulseGain * 0.65f;
        y2 -= impulseGain * 0.25f;
        pitchEnv = pitchDropAmt;
        active = true;
    }

    float process(float baseFreqHz, float decaySec, float pitchDropDecaySec = 0.018f) noexcept
    {
        if (!active)
            return 0.0f;

        if (pitchEnv > 1e-5f)
            pitchEnv *= expDecayCoeff(pitchDropDecaySec, sampleRate);
        else
            pitchEnv = 0.0f;

        const float freq = clampf(baseFreqHz * (1.0f + pitchEnv), 20.0f, sampleRate * 0.42f);
        const float w = kTwoPi * freq / sampleRate;
        const float r = clampf(expDecayCoeff(std::max(0.005f, decaySec), sampleRate), 0.80f, 0.99995f);

        const float a1 = 2.0f * r * std::cos(w);
        const float a2 = r * r;

        float y = a1 * y1 - a2 * y2;
        // Mild analog core saturation prevents runaway while preserving clean low-harmonic sine
        y = softClip(y * 0.85f) * (1.0f / 0.85f);

        y2 = y1;
        y1 = y;

        if (std::abs(y1) < 1e-6f && std::abs(y2) < 1e-6f)
        {
            y1 = 0.0f;
            y2 = 0.0f;
            active = false;
        }

        return y;
    }

    bool isActive() const noexcept { return active; }

private:
    float sampleRate = 48000.0f;
    float y1 = 0.0f;
    float y2 = 0.0f;
    float pitchEnv = 0.0f;
    bool active = false;
};

// Lightweight HIIR-style polyphase allpass 2x halfband oversampler (zero allocations, sample-by-sample)
class Halfband2x
{
public:
    void reset() noexcept
    {
        upA.fill(0.0f);
        upB.fill(0.0f);
        dnA.fill(0.0f);
        dnB.fill(0.0f);
        prevDnB = 0.0f;
    }

    // Takes 1 input sample, produces 2 upsampled samples (s0, s1)
    inline void upsample(float x, float& s0, float& s1) noexcept
    {
        s0 = processBranch(x, kCoeffsA, upA);
        s1 = processBranch(x, kCoeffsB, upB);
    }

    // Takes 2 oversampled samples (s0, s1), produces 1 decimated sample
    inline float downsample(float s0, float s1) noexcept
    {
        const float a = processBranch(s0, kCoeffsA, dnA);
        const float b = processBranch(s1, kCoeffsB, dnB);
        const float out = 0.5f * (a + prevDnB);
        prevDnB = b;
        return out;
    }

    // Helper: process a nonlinear callable at 2x sample rate
    template <typename Fn>
    inline float process2x(float x, Fn&& fn) noexcept
    {
        float s0 = 0.0f, s1 = 0.0f;
        upsample(x, s0, s1);
        s0 = fn(s0);
        s1 = fn(s1);
        return downsample(s0, s1);
    }

private:
    // 4th-order elliptic halfband allpass coefficients (~75 dB stopband attenuation)
    static constexpr std::array<float, 2> kCoeffsA = { 0.16175849836770106f, 0.7330289323414905f };
    static constexpr std::array<float, 2> kCoeffsB = { 0.4178491071508196f,  0.9225263567560582f };

    static inline float processBranch(float x,
                                      const std::array<float, 2>& coeffs,
                                      std::array<float, 4>& state) noexcept
    {
        // Two cascaded 1st-order allpass stages (z^-2 form at 2x, z^-1 per polyphase branch)
        float v = x;
        for (size_t i = 0; i < 2; ++i)
        {
            const float c = coeffs[i];
            const float xPrev = state[i * 2];
            const float yPrev = state[i * 2 + 1];
            const float y = c * (v - yPrev) + xPrev;
            state[i * 2] = v;
            state[i * 2 + 1] = y;
            v = y;
        }
        return v;
    }

    std::array<float, 4> upA{};
    std::array<float, 4> upB{};
    std::array<float, 4> dnA{};
    std::array<float, 4> dnB{};
    float prevDnB = 0.0f;
};

// 4x Oversampler built by cascading two Halfband2x stages
class Oversampler4x
{
public:
    void reset() noexcept
    {
        stage1.reset();
        stage2.reset();
    }

    template <typename Fn>
    inline float process4x(float x, Fn&& fn) noexcept
    {
        float a0 = 0.0f, a1 = 0.0f;
        stage1.upsample(x, a0, a1);

        float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f, b3 = 0.0f;
        stage2.upsample(a0, b0, b1);
        b0 = fn(b0);
        b1 = fn(b1);
        const float d0 = stage2.downsample(b0, b1);

        stage2.upsample(a1, b2, b3);
        b2 = fn(b2);
        b3 = fn(b3);
        const float d1 = stage2.downsample(b2, b3);

        return stage1.downsample(d0, d1);
    }

private:
    Halfband2x stage1;
    Halfband2x stage2;
};

} // namespace volt10::dsp
