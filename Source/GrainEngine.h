#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

// Grain parameters shared by the processor (atomics), the editor (knobs) and saved state.
enum GrainParamId
{
    gDensity, gSize, gPosition, gSpray, gPitchSpread, gShimmer,
    gReverse, gWidth, gDrift, gTone, gFocus, gVolume,
    numGrainParams
};

struct GrainParamSpec
{
    const char* label;    // knob caption
    const char* xmlName;  // state attribute
    float minValue, maxValue, defaultValue, skewCentre;
};

inline const std::array<GrainParamSpec, numGrainParams>& grainParamSpecs()
{
    static const std::array<GrainParamSpec, numGrainParams> specs {{
        { "DENSITY",  "density",    1.0f,   60.0f,  14.0f,  10.0f },  // grains per second
        { "SIZE ms",  "sizeMs",     20.0f,  1000.0f, 220.0f, 200.0f }, // grain length
        { "POSITION", "position",   0.0f,   1.0f,   0.3f,   0.5f },   // playhead in each sample
        { "SPRAY",    "spray",      0.0f,   1.0f,   0.3f,   0.5f },   // random scatter round playhead
        { "PITCH SPR","pitchSpread",0.0f,   1.0f,   0.15f,  0.5f },   // +/- 12 semitones at max
        { "SHIMMER",  "shimmer",    0.0f,   1.0f,   0.1f,   0.5f },   // chance of an octave-up grain
        { "REVERSE",  "reverse",    0.0f,   1.0f,   0.2f,   0.5f },   // chance of a reversed grain
        { "WIDTH",    "width",      0.0f,   1.0f,   0.8f,   0.5f },   // stereo scatter
        { "DRIFT",    "drift",      0.0f,   1.0f,   0.2f,   0.5f },   // self-moving playhead
        { "TONE",     "tone",       0.0f,   1.0f,   0.75f,  0.5f },   // dark .. bright
        { "FOCUS",    "blendFocus", 0.0f,   1.0f,   0.0f,   0.5f },   // blend: 0 = all equal, 1 = selected slot leads
        { "GRAIN VOL","volume",     0.0f,   4.0f,   1.6f,   1.0f },   // up to +12 dB
    }};
    return specs;
}

struct GrainParams
{
    std::array<float, numGrainParams> v {};
    float basePitch = 1.0f;
    bool freeze = false;
    bool blendAll = true;
    int selectedSlot = 0;
};

struct GrainSource
{
    const juce::AudioBuffer<float>* audio = nullptr;
    double sourceRate = 44100.0;
    float levelTrim = 1.0f; // loudness match so quiet samples sit evenly in a blend
};

class GrainEngine
{
public:
    static constexpr int maxSources = 20;
    static constexpr int maxGrains = 96;
    using Sources = std::array<GrainSource, maxSources>;

    void prepare(double sampleRate);
    void reset();

    // Adds the grain cloud into output[startSample, startSample + numSamples).
    void process(juce::AudioBuffer<float>& output, int startSample, int numSamples,
                 const Sources& sources, const GrainParams& params);

    float getPlayhead() const noexcept { return playhead; }

private:
    struct Grain
    {
        bool active = false;
        int source = 0;
        double pos = 0.0, inc = 1.0;
        int length = 0, age = 0;
        float gainL = 0.0f, gainR = 0.0f;
    };

    void spawn(const Sources&, const GrainParams&);
    int pickSource(const Sources&, const GrainParams&);
    static float wrap01(float x) noexcept { x -= std::floor(x); return x; }

    std::array<Grain, maxGrains> grains {};
    juce::Random random;
    double sr = 44100.0;
    double samplesToNext = 0.0;
    float playhead = 0.3f, driftOffset = 0.0f, driftVelocity = 0.0f;
    float lpL = 0.0f, lpR = 0.0f, smoothedVolume = 1.0f;
};
