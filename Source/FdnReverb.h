#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>
#include <cmath>

namespace rato
{
// Stereo reverb built as an 8-line feedback delay network.
//  - pre-delay, then the input is spread over the eight lines
//  - a Hadamard matrix mixes the lines on every pass (dense, smooth tail)
//  - each line has a one-pole low-pass in the loop (high frequencies die first)
//  - read positions drift slowly so the tail does not ring metallically
// Output is wet only.
class FdnReverb
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int maxLen = (int) (sr * 0.25f) + 8;   // up to 250 ms per line at the largest size
        for (auto& line : lines) { line.buffer.assign ((size_t) maxLen, 0.0f); line.write = 0; line.lp = 0.0f; }
        preDelay.assign ((size_t) (sr * 0.1f) + 4, 0.0f);
        preWrite = 0;
        setParameters (0.6f, 0.4f, 1.0f);
    }

    void reset()
    {
        for (auto& line : lines) { std::fill (line.buffer.begin(), line.buffer.end(), 0.0f); line.lp = 0.0f; }
        std::fill (preDelay.begin(), preDelay.end(), 0.0f);
    }

    // size 0..1 (room to hall), damping 0..1 (bright to dark), width 0..1
    void setParameters (float size, float damping, float stereoWidth)
    {
        if (size == lastSize && damping == lastDamping && stereoWidth == width)
            return;
        lastSize = size; lastDamping = damping; width = stereoWidth;

        static const float baseMs[numLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.9f, 67.7f, 73.9f };
        const float scale = 0.55f + 1.6f * size;
        const float rt60 = 0.6f + 7.0f * size * size;                // seconds
        const float cutoff = 16000.0f * std::pow (0.12f, damping);    // in-loop low-pass
        const float lpCoef = std::exp (-juce::MathConstants<float>::twoPi * cutoff / sr);

        for (int i = 0; i < numLines; ++i)
        {
            auto& line = lines[(size_t) i];
            line.delay = juce::jlimit (8.0f, (float) line.buffer.size() - 4.0f, baseMs[i] * scale * 0.001f * sr);
            line.gain = std::pow (10.0f, -3.0f * line.delay / (rt60 * sr));
            line.lpCoef = lpCoef;
            line.modDepth = 0.0006f * sr * (0.6f + 0.1f * (float) i);  // ~0.4-0.8 ms
            line.modRate = (0.13f + 0.07f * (float) i) / sr;
        }
        preSamples = juce::jlimit (1, (int) preDelay.size() - 2, (int) (sr * (0.008f + 0.022f * size)));
    }

    // Processes in place: left/right in -> wet left/right out.
    void process (float* left, float* right, int numSamples)
    {
        constexpr float norm = 0.35355339f;   // 1 / sqrt(8) keeps the Hadamard mix energy-neutral
        for (int n = 0; n < numSamples; ++n)
        {
            // pre-delay (mono sum keeps the tail centred; width comes from the outputs)
            preDelay[(size_t) preWrite] = 0.5f * (left[n] + right[n]);
            int rd = preWrite - preSamples; if (rd < 0) rd += (int) preDelay.size();
            const float in = preDelay[(size_t) rd];
            if (++preWrite >= (int) preDelay.size()) preWrite = 0;

            float y[numLines];
            for (int i = 0; i < numLines; ++i)
            {
                auto& line = lines[(size_t) i];
                line.modPhase += line.modRate; if (line.modPhase >= 1.0f) line.modPhase -= 1.0f;
                // Read position in whole samples + fraction, wrapped with integers only, so a read can
                // never land outside the buffer (float rounding of "position + size" used to do that).
                const int size = (int) line.buffer.size();
                const float d = juce::jlimit (1.0f, (float) (size - 2),
                                              line.delay + line.modDepth * std::sin (juce::MathConstants<float>::twoPi * line.modPhase));
                const int di = (int) d;
                const float frac = d - (float) di;
                int i0 = line.write - di;  if (i0 < 0) i0 += size;   // delay di
                int i1 = i0 - 1;           if (i1 < 0) i1 += size;   // delay di + 1
                const float s = line.buffer[(size_t) i0] + frac * (line.buffer[(size_t) i1] - line.buffer[(size_t) i0]);
                line.lp = s + line.lpCoef * (line.lp - s);       // damping
                y[i] = line.lp * line.gain;
            }

            // fast 8-point Hadamard transform
            for (int h = 1; h < numLines; h <<= 1)
                for (int i = 0; i < numLines; i += h << 1)
                    for (int j = i; j < i + h; ++j)
                    {
                        const float a = y[j], b = y[j + h];
                        y[j] = a + b; y[j + h] = a - b;
                    }

            for (int i = 0; i < numLines; ++i)
            {
                auto& line = lines[(size_t) i];
                line.buffer[(size_t) line.write] = y[i] * norm + in * (i % 2 == 0 ? 1.0f : -1.0f) * 0.5f;
                if (++line.write >= (int) line.buffer.size()) line.write = 0;
            }

            // decorrelated stereo taps
            const float l = (lines[0].lp - lines[2].lp + lines[4].lp - lines[6].lp) * 0.5f;
            const float r = (lines[1].lp - lines[3].lp + lines[5].lp - lines[7].lp) * 0.5f;
            const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * width;
            left[n] = (mid + side) * outputGain;
            right[n] = (mid - side) * outputGain;
        }
    }

private:
    static constexpr int numLines = 8;
    static constexpr float outputGain = 5.0f;   // matches the level of the previous reverb so presets keep their balance
    struct Line
    {
        std::vector<float> buffer;
        int write = 0;
        float delay = 1000.0f, gain = 0.5f, lp = 0.0f, lpCoef = 0.0f;
        float modPhase = 0.0f, modRate = 0.0f, modDepth = 0.0f;
    };
    std::array<Line, numLines> lines;
    std::vector<float> preDelay;
    int preWrite = 0, preSamples = 1;
    float sr = 44100.0f, width = 1.0f, lastSize = -1.0f, lastDamping = -1.0f;
};
} // namespace rato
