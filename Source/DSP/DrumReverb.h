#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace dr
{

// Simple integer delay line (power-of-two circular buffer).
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 2)
            n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        w = 0;
    }

    inline void push (float x)
    {
        buf[(size_t) w] = x;
        w = (w + 1) & mask;
    }

    // d = 0 -> most recently pushed sample
    inline float read (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }

private:
    std::vector<float> buf;
    int mask = 0;
    int w = 0;
};

// Drum reverb: pre-delay -> early reflections + 8-line FDN late tail,
// with transient "duck" and a gate (Gated mode).
class DrumReverb
{
public:
    static constexpr int N = 8;
    static constexpr int NER = 6;

    struct Params
    {
        int mode = 0;            // 0 Room, 1 Plate, 2 Gated
        float decay = 1.4f;      // seconds (RT60)
        float size = 1.0f;       // 0.5 .. 2
        float predelayMs = 12.0f;
        float damping = 50.0f;   // 0..100 %
        float lowCut = 100.0f;   // Hz
        float highCut = 12000.0f; // Hz
        float duck = 40.0f;      // 0..100 %
        float gateMs = 250.0f;   // gate hold (Gated mode)
        float mix = 25.0f;       // 0..100 %
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int maxLine = (int) (sr * 0.45) + 8;
        for (auto& d : lines)
            d.prepare (maxLine);
        pre.prepare ((int) (sr * 0.25) + 8);
        er.prepare ((int) (sr * 0.25) + 8);

        auto c = [this] (double t) { return (float) (1.0 - std::exp (-1.0 / (t * sr))); };
        fastAtk = c (0.0003);
        fastRel = c (0.005);
        slowAtk = c (0.02);
        slowRel = c (0.12);
        duckRel = c (0.15);
        gateOpen = c (0.001);
        gateClose = c (0.02);
        mixSmooth = c (0.02);

        reset();
        setParams (params);
        dryG = dryT;
        wetG = wetT;
    }

    void reset()
    {
        for (auto& d : lines)
            d.reset();
        pre.reset();
        er.reset();
        dampState.fill (0.0f);
        hpState = lp1 = lp2 = 0.0f;
        fastEnv = slowEnv = duckEnv = 0.0f;
        gateCounter = 0;
        gateGain = 0.0f;
        wetPeak = 0.0f;
    }

    void setParams (const Params& p)
    {
        params = p;
        mode = std::clamp (p.mode, 0, 2);
        const float fs = (float) sr;

        for (int k = 0; k < N; ++k)
        {
            len[(size_t) k] = std::max (2, (int) (baseMs[mode][k] * 0.001 * sr * p.size));
            gain[(size_t) k] = std::pow (10.0f, -3.0f * (float) len[(size_t) k]
                                                    / (std::max (0.05f, p.decay) * fs));
        }

        const float dampFc = std::min (0.45f * fs,
                                       16000.0f * std::pow (1500.0f / 16000.0f, p.damping * 0.01f) * dampMul[mode]);
        dampA = 1.0f - std::exp (-6.2831853f * dampFc / fs);

        hpA = 1.0f - std::exp (-6.2831853f * std::max (10.0f, p.lowCut) / fs);
        lpA = 1.0f - std::exp (-6.2831853f * std::min (0.45f * fs, p.highCut) / fs);

        preSamples = std::clamp ((int) (p.predelayMs * 0.001 * sr), 0, (int) (sr * 0.24));
        for (int j = 0; j < NER; ++j)
        {
            erTapL[(size_t) j] = std::max (1, (int) (tapLms[j] * 0.001 * sr * p.size));
            erTapR[(size_t) j] = std::max (1, (int) (tapRms[j] * 0.001 * sr * p.size));
        }

        gateSamples = (int) (p.gateMs * 0.001 * sr);
        duckAmt = std::clamp (p.duck * 0.01f, 0.0f, 1.0f);

        const float mm = std::clamp (p.mix * 0.01f, 0.0f, 1.0f);
        dryT = std::cos (mm * 1.5707963f);
        wetT = std::sin (mm * 1.5707963f);
    }

    void process (float* L, float* R, int n)
    {
        float peak = 0.0f;
        constexpr float invSqrt8 = 0.35355339f;

        for (int i = 0; i < n; ++i)
        {
            const float dryL = L[i];
            const float dryR = R[i];
            const float in = 0.5f * (dryL + dryR);

            // --- transient detection (drives duck and gate) ---
            const float a = std::abs (in);
            fastEnv += (a > fastEnv ? fastAtk : fastRel) * (a - fastEnv);
            slowEnv += (a > slowEnv ? slowAtk : slowRel) * (a - slowEnv);
            const float tr = std::clamp ((fastEnv - slowEnv) * 6.0f, 0.0f, 1.0f);

            duckEnv = tr > duckEnv ? tr : duckEnv + duckRel * (tr - duckEnv);

            if (tr > 0.35f)
                gateCounter = gateSamples;
            else if (gateCounter > 0)
                --gateCounter;

            const float gT = (mode == 2) ? (gateCounter > 0 ? 1.0f : 0.0f) : 1.0f;
            gateGain += (gT > gateGain ? gateOpen : gateClose) * (gT - gateGain);

            // --- input filtering (low cut, 12 dB/oct high cut) ---
            hpState += hpA * (in - hpState);
            float x = in - hpState;
            lp1 += lpA * (x - lp1);
            lp2 += lpA * (lp1 - lp2);
            x = lp2;

            // --- pre-delay ---
            pre.push (x);
            const float p = pre.read (preSamples);

            // --- early reflections ---
            er.push (p);
            float erOutL = 0.0f, erOutR = 0.0f;
            for (int j = 0; j < NER; ++j)
            {
                erOutL += tapGain[j] * er.read (erTapL[(size_t) j]);
                erOutR += tapGain[j] * er.read (erTapR[(size_t) j]);
            }

            // --- late tail: 8-line FDN with Hadamard feedback matrix ---
            float v[N];
            float lateL = 0.0f, lateR = 0.0f;
            for (int k = 0; k < N; ++k)
            {
                const float y = lines[(size_t) k].read (len[(size_t) k] - 1);
                dampState[(size_t) k] += dampA * (y - dampState[(size_t) k]);
                const float yd = dampState[(size_t) k];
                lateL += outSignL[k] * yd;
                lateR += outSignR[k] * yd;
                v[k] = yd * gain[(size_t) k];
            }

            for (int h = 1; h < N; h <<= 1)
                for (int s = 0; s < N; s += h << 1)
                    for (int j = s; j < s + h; ++j)
                    {
                        const float u = v[j], w2 = v[j + h];
                        v[j] = u + w2;
                        v[j + h] = u - w2;
                    }

            for (int k = 0; k < N; ++k)
                lines[(size_t) k].push (v[k] * invSqrt8 + p * injSign[k] * 0.35f);

            // --- wet assembly ---
            float wl = erScale[mode] * 0.4f * erOutL + lateScale[mode] * 1.2f * lateL;
            float wr = erScale[mode] * 0.4f * erOutR + lateScale[mode] * 1.2f * lateR;

            const float dg = (1.0f - duckAmt * duckEnv) * gateGain;
            wl *= dg;
            wr *= dg;

            dryG += mixSmooth * (dryT - dryG);
            wetG += mixSmooth * (wetT - wetG);

            L[i] = dryL * dryG + wl * wetG;
            R[i] = dryR * dryG + wr * wetG;

            peak = std::max (peak, std::max (std::abs (wl), std::abs (wr)));
        }

        wetPeak = peak;
    }

    float getWetPeak() const { return wetPeak; }

private:
    static constexpr float baseMs[3][N] = {
        { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 71.9f }, // Room
        { 11.3f, 13.7f, 17.1f, 19.3f, 23.9f, 27.1f, 31.7f, 37.3f }, // Plate (dense)
        { 19.1f, 23.3f, 27.7f, 31.1f, 37.9f, 41.3f, 47.9f, 53.1f }  // Gated
    };
    static constexpr float tapLms[NER] = { 7.1f, 13.3f, 19.7f, 29.3f, 37.1f, 47.9f };
    static constexpr float tapRms[NER] = { 9.3f, 15.1f, 23.9f, 33.7f, 43.1f, 53.9f };
    static constexpr float tapGain[NER] = { 0.80f, 0.65f, 0.55f, 0.45f, 0.35f, 0.28f };
    static constexpr float erScale[3] = { 1.0f, 0.45f, 1.1f };
    static constexpr float lateScale[3] = { 1.0f, 1.0f, 1.0f };
    static constexpr float dampMul[3] = { 1.0f, 1.5f, 0.9f };
    static constexpr float injSign[N] = { 1, -1, 1, 1, -1, 1, -1, -1 };
    static constexpr float outSignL[N] = { 1, 0, -1, 0, 1, 0, -1, 0 };
    static constexpr float outSignR[N] = { 0, 1, 0, -1, 0, -1, 0, 1 };

    double sr = 48000.0;
    Params params;
    int mode = 0;

    std::array<DelayLine, N> lines;
    DelayLine pre, er;
    std::array<int, N> len {};
    std::array<float, N> gain {};
    std::array<float, N> dampState {};
    std::array<int, NER> erTapL {}, erTapR {};

    float dampA = 0.5f, hpA = 0.01f, lpA = 0.9f;
    float hpState = 0.0f, lp1 = 0.0f, lp2 = 0.0f;
    int preSamples = 0;

    float fastEnv = 0.0f, slowEnv = 0.0f, duckEnv = 0.0f;
    float fastAtk = 0.1f, fastRel = 0.01f, slowAtk = 0.01f, slowRel = 0.001f, duckRel = 0.001f;
    float gateOpen = 0.1f, gateClose = 0.01f, gateGain = 0.0f;
    int gateCounter = 0, gateSamples = 0;
    float duckAmt = 0.0f;

    float dryG = 1.0f, wetG = 0.0f, dryT = 1.0f, wetT = 0.0f, mixSmooth = 0.001f;
    float wetPeak = 0.0f;
};

} // namespace dr
