#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace dr
{

constexpr int MAXT = 256;               // max early-reflection taps per microphone
constexpr float speedOfSound = 343.0f;  // m/s
constexpr float maxTapSeconds = 0.45f;  // reflections later than this are left to the late tail

// Everything that defines the virtual room, the kit position and the two microphones.
struct RoomParams
{
    float W = 8.0f, D = 6.0f, H = 3.5f;    // metres
    float absorb = 25.0f;                  // mean wall absorption, percent
    float srcX = 0.5f, srcY = 0.3f;        // kit position, fraction of W / D
    std::array<float, 2> micX { 0.25f, 0.75f };
    std::array<float, 2> micY { 0.72f, 0.72f };
    std::array<float, 2> micAng { -25.0f, 25.0f };  // degrees, 0 = towards the top of the plan, clockwise
    std::array<int, 2> pat { 2, 2 };                // 0 Omni, 1 Wide cardioid, 2 Cardioid, 3 Hypercardioid, 4 Figure-8

    bool operator== (const RoomParams& o) const
    {
        return W == o.W && D == o.D && H == o.H && absorb == o.absorb && srcX == o.srcX && srcY == o.srcY
            && micX == o.micX && micY == o.micY && micAng == o.micAng && pat == o.pat;
    }
    bool operator!= (const RoomParams& o) const { return ! (*this == o); }
};

// Polar pattern g(theta) = a + (1 - a) * cos(theta)
inline float patternA (int p)
{
    static constexpr float a[5] = { 1.0f, 0.7f, 0.5f, 0.25f, 0.0f };
    return a[std::clamp (p, 0, 4)];
}

// Pickup of a diffuse field relative to an omni capsule (random-incidence response).
inline float patternDiffuse (int p)
{
    const float a = patternA (p);
    return std::sqrt (a * a + (1.0f - a) * (1.0f - a) / 3.0f);
}

struct MicTaps
{
    int n = 0;
    std::array<float, MAXT> delay {};  // seconds
    std::array<float, MAXT> gain {};   // linear, relative to the direct sound at 1 m
    float directDelay = 0.0f;
    float directGain = 0.0f;
};

struct RoomResult
{
    std::array<MicTaps, 2> mic;
    float rt60 = 0.5f;         // seconds (Sabine + air absorption)
    float volume = 0.0f;       // m^3
    float lateOnset = 0.01f;   // seconds, delay before the diffuse tail starts
    std::array<float, 2> lateAmp { 0.0f, 0.0f };  // diffuse-field level per mic, relative to direct at 1 m
};

namespace detail
{
struct AxisImg
{
    float pos;
    int h0;  // reflections on the wall at 0
    int hL;  // reflections on the wall at L
};

inline int axisImages (float L, float s, int K, std::array<AxisImg, 40>& out)
{
    int n = 0;
    for (int k = -K; k <= K; ++k)
    {
        if (2 * std::abs (k) <= K)
            out[(size_t) n++] = { 2.0f * (float) k * L + s, std::abs (k), std::abs (k) };

        const int h0 = k >= 1 ? k - 1 : -k + 1;
        const int hL = k >= 1 ? k : -k;
        if (h0 + hL <= K)
            out[(size_t) n++] = { 2.0f * (float) k * L - s, h0, hL };
    }
    return n;
}
} // namespace detail

inline RoomResult computeRoom (const RoomParams& p, int maxOrder = 4)
{
    RoomResult res;

    const float W = std::max (1.0f, p.W);
    const float D = std::max (1.0f, p.D);
    const float H = std::max (1.0f, p.H);
    const int K = std::clamp (maxOrder, 1, 5);

    // Walls (x=0, x=W, y=0, y=D) share the absorption; the floor is harder, the ceiling softer.
    const float aG = std::clamp (p.absorb * 0.01f, 0.01f, 0.95f);
    const float aw[6] = { aG, aG, aG, aG, std::min (0.95f, aG * 0.6f), std::min (0.95f, aG * 1.4f) };

    // Reflection amplitude per bounce, raised to every possible hit count.
    float rp[6][8];
    for (int w = 0; w < 6; ++w)
    {
        const float r = std::sqrt (1.0f - aw[w]);
        rp[w][0] = 1.0f;
        for (int h = 1; h < 8; ++h)
            rp[w][h] = rp[w][h - 1] * r;
    }

    // Reverberation time (Sabine with air absorption) and diffuse-field level.
    const float V = W * D * H;
    const float S = 2.0f * (D * H + W * H + W * D);
    const float A = D * H * (aw[0] + aw[1]) + W * H * (aw[2] + aw[3]) + W * D * (aw[4] + aw[5]);
    const float air = 4.0f * 0.0008f * V;
    res.volume = V;
    res.rt60 = std::clamp (0.161f * V / (A + air), 0.1f, 12.0f);
    const float aMean = std::min (0.95f, A / S);
    const float Rc = std::max (0.5f, A / (1.0f - aMean));  // room constant
    const float lateBase = std::min (1.5f, 7.09f / std::sqrt (Rc));  // sqrt(16*pi / Rc), capped
    res.lateOnset = std::clamp (std::sqrt (V) * 0.001f, 0.005f, 0.15f);

    // Positions
    const float sx = std::clamp (p.srcX, 0.02f, 0.98f) * W;
    const float sy = std::clamp (p.srcY, 0.02f, 0.98f) * D;
    const float sz = std::min (1.0f, 0.4f * H);
    const float mz = std::min (1.7f, 0.6f * H);

    std::array<detail::AxisImg, 40> ax, ay, az;
    const int nx = detail::axisImages (W, sx, K, ax);
    const int ny = detail::axisImages (D, sy, K, ay);
    const int nz = detail::axisImages (H, sz, K, az);

    for (int m = 0; m < 2; ++m)
    {
        const float mx = std::clamp (p.micX[(size_t) m], 0.02f, 0.98f) * W;
        const float my = std::clamp (p.micY[(size_t) m], 0.02f, 0.98f) * D;
        const float phi = p.micAng[(size_t) m] * 0.017453293f;
        const float axx = std::sin (phi), axy = -std::cos (phi);  // mic axis (horizontal)
        const float pa = patternA (p.pat[(size_t) m]);

        auto& out = res.mic[(size_t) m];
        out.n = 0;

        for (int i = 0; i < nx; ++i)
        {
            const auto& X = ax[(size_t) i];
            for (int j = 0; j < ny; ++j)
            {
                const auto& Y = ay[(size_t) j];
                if (X.h0 + X.hL + Y.h0 + Y.hL > K)
                    continue;

                for (int k = 0; k < nz; ++k)
                {
                    const auto& Z = az[(size_t) k];
                    const int hits = X.h0 + X.hL + Y.h0 + Y.hL + Z.h0 + Z.hL;
                    if (hits > K)
                        continue;

                    const float dx = X.pos - mx, dy = Y.pos - my, dz = Z.pos - mz;
                    const float dist = std::max (0.05f, std::sqrt (dx * dx + dy * dy + dz * dz));
                    const float delay = dist / speedOfSound;
                    const float cosT = (axx * dx + axy * dy) / dist;
                    const float pol = pa + (1.0f - pa) * cosT;
                    const float distGain = 1.0f / std::max (dist, 0.5f);

                    if (hits == 0)
                    {
                        out.directDelay = delay;
                        out.directGain = pol * distGain;
                        continue;
                    }

                    if (delay > maxTapSeconds || out.n >= MAXT)
                        continue;

                    const float refl = rp[0][X.h0] * rp[1][X.hL] * rp[2][Y.h0] * rp[3][Y.hL]
                                     * rp[4][Z.h0] * rp[5][Z.hL];
                    out.delay[(size_t) out.n] = delay;
                    out.gain[(size_t) out.n] = refl * pol * distGain;
                    ++out.n;
                }
            }
        }

        res.lateAmp[(size_t) m] = lateBase * patternDiffuse (p.pat[(size_t) m]);
    }

    return res;
}

} // namespace dr
