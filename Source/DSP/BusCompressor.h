#pragma once

#include <algorithm>
#include <cmath>

namespace dr
{

// Classic "glue" bus compressor in the style of the well-known console bus compressors:
// stereo-linked peak detector with a sidechain high-pass, soft knee, stepped ratio / attack / release
// (including a program-dependent Auto release), make-up gain and a parallel mix.
class BusCompressor
{
public:
    struct Params
    {
        bool on = false;
        float thresholdDb = -14.0f;
        int ratioIdx = 2;      // 1.5:1, 2:1, 4:1, 10:1
        int attackIdx = 3;     // 0.1, 0.3, 1, 3, 10, 30 ms
        int releaseIdx = 1;    // 0.1, 0.3, 0.6, 1.2 s, Auto
        float makeupDb = 0.0f;
        float mix = 100.0f;    // percent compressed signal (parallel compression below 100)
        float scHpfHz = 60.0f; // sidechain high-pass
    };

    static float ratioValue (int i)
    {
        static constexpr float v[4] = { 1.5f, 2.0f, 4.0f, 10.0f };
        return v[std::clamp (i, 0, 3)];
    }
    static float attackMs (int i)
    {
        static constexpr float v[6] = { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
        return v[std::clamp (i, 0, 5)];
    }
    // returns seconds, or -1 for Auto
    static float releaseSec (int i)
    {
        static constexpr float v[5] = { 0.1f, 0.3f, 0.6f, 1.2f, -1.0f };
        return v[std::clamp (i, 0, 4)];
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
        setParams (params);
    }

    void reset()
    {
        hpL = hpR = 0.0f;
        grFast = grSlow = gr = 0.0f;
    }

    void setParams (const Params& p)
    {
        params = p;
        on = p.on;
        thresh = p.thresholdDb;
        ratio = ratioValue (p.ratioIdx);
        invRatioTerm = 1.0f - 1.0f / ratio;
        makeupLin = std::pow (10.0f, p.makeupDb / 20.0f);
        mixF = std::clamp (p.mix * 0.01f, 0.0f, 1.0f);

        auto coef = [this] (double t) { return (float) (1.0 - std::exp (-1.0 / (std::max (1.0e-5, t) * sr))); };
        atk = coef (attackMs (p.attackIdx) * 0.001);
        const float rel = releaseSec (p.releaseIdx);
        autoRelease = rel < 0.0f;
        if (autoRelease)
        {
            relFast = coef (0.08);
            relSlow = coef (0.9);
        }
        else
        {
            relFast = relSlow = coef (rel);
        }
        hpA = 1.0f - std::exp (-6.2831853f * std::max (10.0f, p.scHpfHz) / (float) sr);
    }

    // Processes one stereo sample in place.
    inline void process (float& l, float& r)
    {
        if (! on)
        {
            // fall back to no reduction without clicking
            grFast *= 0.999f;
            grSlow *= 0.999f;
            gr = 0.5f * (grFast + grSlow);
            return;
        }

        hpL += hpA * (l - hpL);
        hpR += hpA * (r - hpR);
        const float peak = std::max (std::abs (l - hpL), std::abs (r - hpR));
        const float lvlDb = 20.0f * std::log10 (std::max (peak, 1.0e-6f));

        // gain computer with a 6 dB soft knee
        constexpr float knee = 6.0f;
        const float over = lvlDb - thresh;
        float target = 0.0f;
        if (2.0f * over > knee)
            target = over * invRatioTerm;
        else if (2.0f * over > -knee)
        {
            const float x = over + knee * 0.5f;
            target = invRatioTerm * x * x / (2.0f * knee);
        }

        grFast += (target > grFast ? atk : relFast) * (target - grFast);
        grSlow += (target > grSlow ? atk : relSlow) * (target - grSlow);
        gr = autoRelease ? 0.5f * (grFast + grSlow) : grFast;

        const float g = std::pow (10.0f, -gr / 20.0f) * makeupLin;
        l = l * (1.0f - mixF) + l * g * mixF;
        r = r * (1.0f - mixF) + r * g * mixF;
    }

    float getGrDb() const { return gr; }

private:
    double sr = 48000.0;
    Params params;
    bool on = false;
    float thresh = -14.0f, ratio = 4.0f, invRatioTerm = 0.75f;
    float makeupLin = 1.0f, mixF = 1.0f;
    float atk = 0.01f, relFast = 0.001f, relSlow = 0.001f;
    bool autoRelease = false;
    float hpA = 0.01f, hpL = 0.0f, hpR = 0.0f;
    float grFast = 0.0f, grSlow = 0.0f, gr = 0.0f;
};

} // namespace dr
