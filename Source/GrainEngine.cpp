#include "GrainEngine.h"
#include <cmath>

void GrainEngine::prepare(double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    reset();
}

void GrainEngine::reset()
{
    for (auto& g : grains) g.active = false;
    samplesToNext = 0.0;
    driftOffset = driftVelocity = 0.0f;
    lpL = lpR = 0.0f;
}

int GrainEngine::pickSource(const Sources& sources, const GrainParams& p)
{
    auto loaded = [&](int i) { return sources[(size_t) i].audio != nullptr && sources[(size_t) i].audio->getNumSamples() > 64; };

    if (! p.blendAll)
        return loaded(p.selectedSlot) ? p.selectedSlot : -1;

    // Blend mode: every loaded slot can feed the cloud. FOCUS tilts the odds toward the selected slot.
    const float focus = p.v[gFocus];
    std::array<float, maxSources> weights {};
    float total = 0.0f;
    for (int i = 0; i < maxSources; ++i)
    {
        if (! loaded(i)) continue;
        weights[(size_t) i] = (i == p.selectedSlot) ? 1.0f : 1.0f - 0.97f * focus;
        total += weights[(size_t) i];
    }
    if (total <= 0.0f) return -1;

    float r = random.nextFloat() * total;
    for (int i = 0; i < maxSources; ++i)
    {
        r -= weights[(size_t) i];
        if (weights[(size_t) i] > 0.0f && r <= 0.0f) return i;
    }
    for (int i = maxSources - 1; i >= 0; --i)
        if (weights[(size_t) i] > 0.0f) return i;
    return -1;
}

void GrainEngine::spawn(const Sources& sources, const GrainParams& p)
{
    const int src = pickSource(sources, p);
    if (src < 0) return;

    Grain* slot = nullptr;
    for (auto& g : grains)
        if (! g.active) { slot = &g; break; }
    if (slot == nullptr) return; // cloud is full

    const auto& source = sources[(size_t) src];
    const int n = source.audio->getNumSamples();

    const float sizeJitter = 0.75f + 0.5f * random.nextFloat();
    const int length = juce::jmax(64, (int) (p.v[gSize] * 0.001f * sizeJitter * (float) sr));

    float semis = (random.nextFloat() * 2.0f - 1.0f) * p.v[gPitchSpread] * 12.0f;
    if (random.nextFloat() < p.v[gShimmer]) semis += 12.0f;
    const double ratio = p.basePitch * std::pow(2.0, semis / 12.0);
    double inc = ratio * source.sourceRate / sr;
    const bool reversed = random.nextFloat() < p.v[gReverse];

    // Same normalised playhead in every sample, so a blend scans all slots together.
    const float centre = wrap01(playhead + (random.nextFloat() * 2.0f - 1.0f) * p.v[gSpray] * 0.5f);
    const double span = inc * length;
    double start = centre * (n - 1);
    if (span >= n - 2)
        start = reversed ? n - 2 : 0.0;
    else if (reversed)
        start = juce::jlimit(span, (double) (n - 2), start);
    else
        start = juce::jlimit(0.0, (double) (n - 2) - span, start);

    const float pan = 0.5f + (random.nextFloat() * 2.0f - 1.0f) * p.v[gWidth] * 0.5f;
    const float amp = source.levelTrim * (0.7f + 0.3f * random.nextFloat());

    slot->active = true;
    slot->source = src;
    slot->pos = start;
    slot->inc = reversed ? -inc : inc;
    slot->length = length;
    slot->age = 0;
    slot->gainL = amp * std::cos(pan * juce::MathConstants<float>::halfPi);
    slot->gainR = amp * std::sin(pan * juce::MathConstants<float>::halfPi);
}

void GrainEngine::process(juce::AudioBuffer<float>& output, int startSample, int numSamples,
                          const Sources& sources, const GrainParams& p)
{
    if (numSamples <= 0) return;

    // Generative drift: a slow random walk plus a gentle forward crawl through the material.
    const float blockSeconds = (float) (numSamples / sr);
    if (! p.freeze)
    {
        driftVelocity = 0.97f * driftVelocity + 0.03f * (random.nextFloat() * 2.0f - 1.0f);
        driftOffset = wrap01(driftOffset + p.v[gDrift] * blockSeconds * (0.02f + 0.25f * driftVelocity));
    }
    playhead = wrap01(p.v[gPosition] + driftOffset);

    const double interval = sr / juce::jmax(0.5f, p.v[gDensity]);
    const float overlap = p.v[gDensity] * p.v[gSize] * 0.001f;
    const float norm = 1.0f / std::sqrt(juce::jmax(1.0f, overlap * 0.5f));
    const float cutoff = 400.0f * std::pow(2.0f, p.v[gTone] * 5.6f);
    const float lpCoef = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * juce::jmin(cutoff, (float) sr * 0.45f) / (float) sr);
    const float targetVolume = p.v[gVolume];

    float* outL = output.getWritePointer(0);
    float* outR = output.getNumChannels() > 1 ? output.getWritePointer(1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        samplesToNext -= 1.0;
        if (samplesToNext <= 0.0)
        {
            spawn(sources, p);
            // Irregular spacing keeps the texture organic rather than rhythmic.
            samplesToNext += interval * (0.5 + random.nextDouble());
        }

        float l = 0.0f, r = 0.0f;
        for (auto& g : grains)
        {
            if (! g.active) continue;
            const auto* audio = sources[(size_t) g.source].audio;
            if (audio == nullptr) { g.active = false; continue; }
            const int n = audio->getNumSamples();
            const int idx = (int) g.pos;
            if (idx < 0 || idx >= n - 1 || g.age >= g.length) { g.active = false; continue; }

            const float frac = (float) (g.pos - idx);
            const float* c0 = audio->getReadPointer(0);
            const float* c1 = audio->getReadPointer(juce::jmin(1, audio->getNumChannels() - 1));
            const float sL = c0[idx] + (c0[idx + 1] - c0[idx]) * frac;
            const float sR = c1[idx] + (c1[idx + 1] - c1[idx]) * frac;
            const float window = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * (float) g.age / (float) g.length);

            l += sL * window * g.gainL;
            r += sR * window * g.gainR;
            g.pos += g.inc;
            ++g.age;
        }

        lpL += lpCoef * (l * norm - lpL);
        lpR += lpCoef * (r * norm - lpR);
        smoothedVolume += 0.0005f * (targetVolume - smoothedVolume);

        // Soft saturation lets the boosted volume get loud without hard clipping.
        const float yL = std::tanh(lpL * smoothedVolume);
        const float yR = std::tanh(lpR * smoothedVolume);
        if (outR != nullptr)
        {
            outL[startSample + i] += yL;
            outR[startSample + i] += yR;
        }
        else
            outL[startSample + i] += 0.5f * (yL + yR);
    }
}
