#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "BusCompressor.h"
#include "RoomModel.h"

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

// Drum room reverb.
//   input -> filters -> pre-delay -> [ geometric early reflections (2 mics) + direct ]
//                                  -> [ 8-line FDN late tail, level and RT60 from the room ]
//   wet -> transient duck -> gate (Gated mode) -> mix
class DrumReverb
{
public:
    static constexpr int N = 8;

    struct Params
    {
        int mode = 0;              // 0 Room, 1 Plate, 2 Gated
        float decayScale = 1.0f;   // multiplies the RT60 computed from the room
        float predelayMs = 12.0f;
        float damping = 50.0f;     // 0..100 %
        float lowCut = 100.0f;     // Hz
        float highCut = 12000.0f;  // Hz
        float duck = 40.0f;        // 0..100 %
        float gateMs = 250.0f;     // gate hold (Gated mode)
        float direct = 0.0f;       // 0..100 %, direct sound picked up by the mics
        float mix = 25.0f;         // 0..100 %
        float outGainDb = 0.0f;    // output level
        bool compToRoom = false;   // feed the compressed signal to the room (default: room hears the raw kit)
        BusCompressor::Params comp;
        RoomParams room;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int maxLine = (int) (sr * 0.6) + 8;
        for (auto& d : lines)
            d.prepare (maxLine);
        pre.prepare ((int) (sr * 0.8) + 8);

        auto c = [this] (double t) { return (float) (1.0 - std::exp (-1.0 / (t * sr))); };
        fastAtk = c (0.0003);
        fastRel = c (0.005);
        slowAtk = c (0.02);
        slowRel = c (0.12);
        duckRel = c (0.15);
        gateOpen = c (0.001);
        gateClose = c (0.02);
        mixSmooth = c (0.02);
        fadeInc = (float) (1.0 / (0.04 * sr));

        comp.prepare (sampleRate);
        reset();
        roomValid = false;
        setParams (params);
        bankOld = bankCur;
        fade = 1.0f;
        dryG = dryT;
        wetG = wetT;
        outG = outT;
    }

    void reset()
    {
        for (auto& d : lines)
            d.reset();
        pre.reset();
        dampState.fill (0.0f);
        hpState = lp1 = lp2 = 0.0f;
        fastEnv = slowEnv = duckEnv = 0.0f;
        gateCounter = 0;
        gateGain = 0.0f;
        wetPeak = 0.0f;
        outPeak = 0.0f;
        grMax = 0.0f;
        comp.reset();
    }

    void setParams (const Params& p)
    {
        params = p;
        mode = std::clamp (p.mode, 0, 2);
        const float fs = (float) sr;

        // --- room (rebuilt only when geometry / mics change) ---
        if (! roomValid || p.room != roomCached)
        {
            roomCached = p.room;
            result = computeRoom (p.room);

            bankOld = bankCur;
            buildBank (result, bankCur);
            fade = roomValid ? 0.0f : 1.0f;
            roomValid = true;

            fdnScale = std::clamp (std::cbrt (result.volume / 100.0f), 0.5f, 2.5f);
            lateOnsetSamples = std::clamp ((int) (result.lateOnset * sr), 0, (int) (0.15 * sr));
        }

        decayT = std::clamp (result.rt60 * p.decayScale, 0.1f, 15.0f);

        for (int k = 0; k < N; ++k)
        {
            len[(size_t) k] = std::max (2, (int) (baseMs[mode][k] * 0.001 * sr * fdnScale));
            gain[(size_t) k] = std::pow (10.0f, -3.0f * (float) len[(size_t) k] / (decayT * fs));
        }

        const float lateNorm = 1.0f / rawLevel (mode, decayT);
        for (int ch = 0; ch < 2; ++ch)
            lateGain[(size_t) ch] = result.lateAmp[(size_t) ch] * lateNorm * lateScale[mode] * outTrim;
        erGain = erScale[mode] * outTrim;

        const float dampFc = std::min (0.45f * fs,
                                       16000.0f * std::pow (1500.0f / 16000.0f, p.damping * 0.01f) * dampMul[mode]);
        dampA = 1.0f - std::exp (-6.2831853f * dampFc / fs);

        hpA = 1.0f - std::exp (-6.2831853f * std::max (10.0f, p.lowCut) / fs);
        lpA = 1.0f - std::exp (-6.2831853f * std::min (0.45f * fs, p.highCut) / fs);

        preSamples = std::clamp ((int) (p.predelayMs * 0.001 * sr), 0, (int) (sr * 0.2));
        gateSamples = (int) (p.gateMs * 0.001 * sr);
        duckAmt = std::clamp (p.duck * 0.01f, 0.0f, 1.0f);
        directAmt = std::clamp (p.direct * 0.01f, 0.0f, 1.0f);

        comp.setParams (p.comp);
        compToRoom = p.compToRoom;
        outT = std::pow (10.0f, std::clamp (p.outGainDb, -60.0f, 24.0f) / 20.0f);

        const float mm = std::clamp (p.mix * 0.01f, 0.0f, 1.0f);
        dryT = std::cos (mm * 1.5707963f);
        wetT = std::sin (mm * 1.5707963f);
    }

    void process (float* L, float* R, int n)
    {
        float peak = 0.0f;
        float oPeak = 0.0f;
        float gMax = 0.0f;
        constexpr float invSqrt8 = 0.35355339f;

        for (int i = 0; i < n; ++i)
        {
            const float dryL = L[i];
            const float dryR = R[i];

            // --- bus compressor on the direct (dry) path ---
            float cL = dryL, cR = dryR;
            comp.process (cL, cR);
            gMax = std::max (gMax, comp.getGrDb());

            const float in = compToRoom ? 0.5f * (cL + cR) : 0.5f * (dryL + dryR);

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

            pre.push (x);

            // --- geometric early reflections + direct sound, mic A -> left, mic B -> right ---
            float erL, erR;
            if (fade < 1.0f)
            {
                const float oL = sumBank (bankOld, 0), oR = sumBank (bankOld, 1);
                const float nL = sumBank (bankCur, 0), nR = sumBank (bankCur, 1);
                erL = oL + fade * (nL - oL);
                erR = oR + fade * (nR - oR);
                fade = std::min (1.0f, fade + fadeInc);
            }
            else
            {
                erL = sumBank (bankCur, 0);
                erR = sumBank (bankCur, 1);
            }

            // --- late tail: 8-line FDN with Hadamard feedback matrix ---
            const float pLate = pre.read (preSamples + lateOnsetSamples);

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
                lines[(size_t) k].push (v[k] * invSqrt8 + pLate * injSign[k] * 0.35f);

            // --- wet assembly ---
            float wl = erGain * erL + lateGain[0] * lateL;
            float wr = erGain * erR + lateGain[1] * lateR;

            const float dg = (1.0f - duckAmt * duckEnv) * gateGain;
            wl *= dg;
            wr *= dg;

            dryG += mixSmooth * (dryT - dryG);
            wetG += mixSmooth * (wetT - wetG);

            outG += mixSmooth * (outT - outG);

            L[i] = (cL * dryG + wl * wetG) * outG;
            R[i] = (cR * dryG + wr * wetG) * outG;

            oPeak = std::max (oPeak, std::max (std::abs (L[i]), std::abs (R[i])));

            peak = std::max (peak, std::max (std::abs (wl), std::abs (wr)));
        }

        wetPeak = peak;
        outPeak = oPeak;
        grMax = gMax;
    }

    float getWetPeak() const { return wetPeak; }
    float getOutPeak() const { return outPeak; }
    float getGainReductionDb() const { return grMax; }
    float getDecaySeconds() const { return decayT; }
    const RoomResult& getRoomResult() const { return result; }

private:
    struct Bank
    {
        std::array<int, 2> n { 0, 0 };
        std::array<std::array<int, MAXT>, 2> d {};
        std::array<std::array<float, MAXT>, 2> g {};
        std::array<int, 2> dd { 0, 0 };
        std::array<float, 2> dg { 0.0f, 0.0f };
    };

    void buildBank (const RoomResult& r, Bank& b) const
    {
        const int maxD = (int) (maxTapSeconds * sr);
        for (size_t ch = 0; ch < 2; ++ch)
        {
            const auto& m = r.mic[ch];
            b.n[ch] = m.n;
            for (int j = 0; j < m.n; ++j)
            {
                b.d[ch][(size_t) j] = std::clamp ((int) (m.delay[(size_t) j] * sr), 0, maxD);
                b.g[ch][(size_t) j] = m.gain[(size_t) j];
            }
            b.dd[ch] = std::clamp ((int) (m.directDelay * sr), 0, maxD);
            b.dg[ch] = m.directGain;
        }
    }

    inline float sumBank (const Bank& b, int ch) const
    {
        float s = 0.0f;
        const int cnt = b.n[(size_t) ch];
        const auto& dl = b.d[(size_t) ch];
        const auto& gn = b.g[(size_t) ch];
        for (int j = 0; j < cnt; ++j)
            s += gn[(size_t) j] * pre.read (preSamples + dl[(size_t) j]);
        s += directAmt * b.dg[(size_t) ch] * pre.read (preSamples + b.dd[(size_t) ch]);
        return s;
    }

    static constexpr float baseMs[3][N] = {
        { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 71.9f }, // Room
        { 11.3f, 13.7f, 17.1f, 19.3f, 23.9f, 27.1f, 31.7f, 37.3f }, // Plate (dense)
        { 19.1f, 23.3f, 27.7f, 31.1f, 37.9f, 41.3f, 47.9f, 53.1f }  // Gated
    };
    static constexpr float erScale[3] = { 1.0f, 0.3f, 1.0f };
    static constexpr float lateScale[3] = { 1.0f, 1.0f, 1.0f };
    static constexpr float dampMul[3] = { 1.0f, 1.5f, 0.9f };
    static constexpr float injSign[N] = { 1, -1, 1, 1, -1, 1, -1, -1 };
    static constexpr float outSignL[N] = { 1, 0, -1, 0, 1, 0, -1, 0 };
    static constexpr float outSignR[N] = { 0, 1, 0, -1, 0, -1, 0, 1 };

    // Output level of the raw FDN (per unit gain, per unit input rms) measured with noise,
    // used to make the late tail level independent of decay time. See tests in the project notes.
    static float rawLevel (int m, float T)
    {
        static constexpr float grid[10] = { 0.1f, 0.18f, 0.324f, 0.583f, 1.05f, 1.89f, 3.401f, 6.122f, 11.02f, 15.0f };
        static constexpr float tab[3][10] = {
            { 0.365f, 0.366f, 0.372f, 0.392f, 0.428f, 0.481f, 0.548f, 0.628f, 0.720f, 0.777f },
            { 0.435f, 0.450f, 0.478f, 0.527f, 0.595f, 0.683f, 0.784f, 0.906f, 1.055f, 1.133f },
            { 0.351f, 0.355f, 0.368f, 0.394f, 0.433f, 0.489f, 0.561f, 0.647f, 0.744f, 0.809f }
        };
        T = std::clamp (T, grid[0], grid[9]);
        int i = 0;
        while (i < 8 && T >= grid[i + 1])
            ++i;
        const float f = std::log (T / grid[i]) / std::log (grid[i + 1] / grid[i]);
        return tab[m][i] + f * (tab[m][i + 1] - tab[m][i]);
    }

    static constexpr float outTrim = 2.0f;

    double sr = 48000.0;
    Params params;
    int mode = 0;

    RoomParams roomCached;
    RoomResult result;
    bool roomValid = false;
    Bank bankCur, bankOld;
    float fade = 1.0f, fadeInc = 0.001f;

    std::array<DelayLine, N> lines;
    DelayLine pre;
    std::array<int, N> len {};
    std::array<float, N> gain {};
    std::array<float, N> dampState {};
    float fdnScale = 1.0f;
    float decayT = 1.0f;
    int lateOnsetSamples = 0;
    std::array<float, 2> lateGain { 0.0f, 0.0f };
    float erGain = 1.0f;

    float dampA = 0.5f, hpA = 0.01f, lpA = 0.9f;
    float hpState = 0.0f, lp1 = 0.0f, lp2 = 0.0f;
    int preSamples = 0;

    float fastEnv = 0.0f, slowEnv = 0.0f, duckEnv = 0.0f;
    float fastAtk = 0.1f, fastRel = 0.01f, slowAtk = 0.01f, slowRel = 0.001f, duckRel = 0.001f;
    float gateOpen = 0.1f, gateClose = 0.01f, gateGain = 0.0f;
    int gateCounter = 0, gateSamples = 0;
    float duckAmt = 0.0f, directAmt = 0.0f;

    float dryG = 1.0f, wetG = 0.0f, dryT = 1.0f, wetT = 0.0f, mixSmooth = 0.001f;
    float outG = 1.0f, outT = 1.0f;
    float wetPeak = 0.0f, outPeak = 0.0f, grMax = 0.0f;
    BusCompressor comp;
    bool compToRoom = false;
};

} // namespace dr
