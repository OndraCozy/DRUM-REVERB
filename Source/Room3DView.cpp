#include "Room3DView.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using dr3d::Vec3;

namespace
{
constexpr float kPi = 3.14159265f;

inline float clampFrac (float f) { return std::clamp (f, 0.02f, 0.98f); }

inline juce::Point<float> pr (const dr3d::Camera& cam, Vec3 p)
{
    float sx = 0.0f, sy = 0.0f, d = 0.0f;
    cam.project (p, sx, sy, d);
    return { sx, sy };
}

// Deterministic pseudo random number in 0..1 (for panel layout and wood tones).
inline float hash01 (int a, int b, int c)
{
    unsigned h = (unsigned) a * 374761393u + (unsigned) b * 668265263u + (unsigned) c * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float) (h & 0xffffu) / 65535.0f;
}

inline juce::Colour shadeColour (juce::Colour c, float shade)
{
    return c.interpolatedWith (juce::Colours::black, 1.0f - std::clamp (shade, 0.0f, 1.0f));
}

juce::Path polyPath (const dr3d::Camera& cam, const std::vector<Vec3>& pts)
{
    juce::Path p;
    for (size_t i = 0; i < pts.size(); ++i)
    {
        const auto q = pr (cam, pts[i]);
        if (i == 0)
            p.startNewSubPath (q);
        else
            p.lineTo (q);
    }
    p.closeSubPath();
    return p;
}

// Fill plus a hairline stroke in the same colour, so neighbouring polygons leave no seams.
void fillPoly (juce::Graphics& g, const dr3d::Camera& cam, const std::vector<Vec3>& pts)
{
    const auto p = polyPath (cam, pts);
    g.fillPath (p);
    g.strokePath (p, juce::PathStrokeType (0.7f));
}

void line3 (juce::Graphics& g, const dr3d::Camera& cam, Vec3 a, Vec3 b, float thickness)
{
    g.drawLine (juce::Line<float> (pr (cam, a), pr (cam, b)), thickness);
}

juce::Path circlePath (const dr3d::Camera& cam, Vec3 centre, Vec3 normal, float radius, int seg = 32)
{
    const Vec3 a = dr3d::normalize (normal);
    const Vec3 tmp = std::abs (a.z) < 0.9f ? Vec3 { 0.0f, 0.0f, 1.0f } : Vec3 { 1.0f, 0.0f, 0.0f };
    const Vec3 u = dr3d::normalize (dr3d::cross (a, tmp));
    const Vec3 v = dr3d::cross (a, u);
    juce::Path p;
    for (int i = 0; i < seg; ++i)
    {
        const float t = 2.0f * kPi * (float) i / (float) seg;
        const auto q = pr (cam, centre + (u * std::cos (t) + v * std::sin (t)) * radius);
        if (i == 0)
            p.startNewSubPath (q);
        else
            p.lineTo (q);
    }
    p.closeSubPath();
    return p;
}

const Vec3 lightDir = dr3d::normalize (Vec3 { -0.4f, 0.5f, 0.75f });

// Shaded cylinder (drum shell, cymbal, stool). headPlus / headMinus are the caps at +axis / -axis.
void drawCylinder (juce::Graphics& g, const dr3d::Camera& cam, Vec3 centre, Vec3 axis, float radius,
                   float height, juce::Colour shell, juce::Colour headPlus, juce::Colour headMinus,
                   juce::Colour rim, bool drawRims)
{
    const Vec3 a = dr3d::normalize (axis);
    const Vec3 tmp = std::abs (a.z) < 0.9f ? Vec3 { 0.0f, 0.0f, 1.0f } : Vec3 { 1.0f, 0.0f, 0.0f };
    const Vec3 u = dr3d::normalize (dr3d::cross (a, tmp));
    const Vec3 v = dr3d::cross (a, u);
    const Vec3 c0 = centre - a * (height * 0.5f);
    const Vec3 c1 = centre + a * (height * 0.5f);
    constexpr int seg = 28;

    auto ringPt = [&] (const Vec3& c, float t) { return c + (u * std::cos (t) + v * std::sin (t)) * radius; };

    struct Quad
    {
        float depth;
        int i;
        float shade;
    };
    std::vector<Quad> quads;
    for (int i = 0; i < seg; ++i)
    {
        const float tm = 2.0f * kPi * ((float) i + 0.5f) / (float) seg;
        const Vec3 n = u * std::cos (tm) + v * std::sin (tm);
        const Vec3 mid = centre + n * radius;
        if (dr3d::dot (n, cam.pos - mid) <= 0.0f)
            continue;
        quads.push_back ({ dr3d::dot (mid - cam.pos, cam.fwd), i,
                           0.3f + 0.7f * std::max (0.0f, dr3d::dot (n, lightDir)) });
    }
    std::sort (quads.begin(), quads.end(), [] (const Quad& x, const Quad& y) { return x.depth > y.depth; });

    for (const auto& q : quads)
    {
        const float t0 = 2.0f * kPi * (float) q.i / (float) seg;
        const float t1 = 2.0f * kPi * (float) (q.i + 1) / (float) seg;
        const auto col = shadeColour (shell, q.shade);
        g.setColour (col);
        fillPoly (g, cam, { ringPt (c0, t0), ringPt (c0, t1), ringPt (c1, t1), ringPt (c1, t0) });
    }

    auto cap = [&] (const Vec3& c, const Vec3& n, juce::Colour head) {
        if (dr3d::dot (n, cam.pos - c) <= 0.0f)
            return;
        const auto path = circlePath (cam, c, n, radius, seg);
        g.setColour (shadeColour (head, 0.45f + 0.55f * std::max (0.0f, dr3d::dot (n, lightDir))));
        g.fillPath (path);
        if (drawRims)
        {
            g.setColour (rim);
            g.strokePath (path, juce::PathStrokeType (1.8f));
        }
    };
    cap (c1, a, headPlus);
    cap (c0, a * -1.0f, headMinus);
}

struct Face
{
    Vec3 o, u, v, n;
    int id;
};

struct Obj
{
    float depth;
    std::function<void()> draw;
};
} // namespace

//==============================================================================
dr3d::Camera Room3DView::makeCamera (const dr::RoomParams& rp) const
{
    dr3d::Camera cam;
    cam.setup (rp.W, rp.D, rp.H, yaw, pitch, zoom, (float) getWidth(), (float) getHeight());
    return cam;
}

void Room3DView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a1e27), 0.0f, 0.0f,
                                             juce::Colour (0xff0a0c10), 0.0f, bounds.getHeight(), false));
    g.fillRoundedRectangle (bounds, 10.0f);

    const auto rp = proc.getRoomParams();
    const auto res = dr::computeRoom (rp);
    const auto cam = makeCamera (rp);
    const float W = rp.W, D = rp.D, H = rp.H;

    const float sx = clampFrac (rp.srcX) * W;
    const float sy = clampFrac (rp.srcY) * D;
    const float sz = std::min (1.0f, 0.4f * H);
    const float mz = std::min (1.7f, 0.6f * H);
    const Vec3 K { sx, sy, 0.0f };
    const Vec3 S { sx, sy, sz };
    const float patR = std::clamp (0.1f * std::max (W, D), 0.7f, 2.2f);

    // ---------- room faces ----------
    const Face faces[6] = {
        { { 0, 0, 0 }, { W, 0, 0 }, { 0, D, 0 }, { 0, 0, 1 }, 0 },    // floor
        { { 0, 0, H }, { W, 0, 0 }, { 0, D, 0 }, { 0, 0, -1 }, 1 },   // ceiling
        { { 0, 0, 0 }, { 0, D, 0 }, { 0, 0, H }, { 1, 0, 0 }, 2 },    // x = 0
        { { W, 0, 0 }, { 0, D, 0 }, { 0, 0, H }, { -1, 0, 0 }, 3 },   // x = W
        { { 0, 0, 0 }, { W, 0, 0 }, { 0, 0, H }, { 0, 1, 0 }, 4 },    // y = 0
        { { 0, D, 0 }, { W, 0, 0 }, { 0, 0, H }, { 0, -1, 0 }, 5 },   // y = D
    };
    auto facePt = [] (const Face& f, float s, float t) { return f.o + f.u * s + f.v * t; };
    auto faceVisible = [&] (const Face& f) {
        return dr3d::dot (f.n, cam.pos - facePt (f, 0.5f, 0.5f)) > 0.0f;
    };

    // floor: wooden planks along x
    {
        const auto& f = faces[0];
        const int n = std::clamp ((int) (D / 0.22f), 10, 70);
        for (int k = 0; k < n; ++k)
        {
            const float t0 = (float) k / (float) n, t1 = (float) (k + 1) / (float) n;
            const float tone = 0.78f + 0.3f * hash01 (7, k, 3);
            g.setColour (shadeColour (juce::Colour (0xff8a6038), tone * 0.8f));
            fillPoly (g, cam, { facePt (f, 0, t0), facePt (f, 1, t0), facePt (f, 1, t1), facePt (f, 0, t1) });
        }
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.strokePath (polyPath (cam, { facePt (f, 0, 0), facePt (f, 1, 0), facePt (f, 1, 1), facePt (f, 0, 1) }),
                      juce::PathStrokeType (1.0f));
    }

    // walls and ceiling that face the camera, far to near
    {
        std::vector<std::pair<float, int>> order;
        for (int i = 1; i < 6; ++i)
            if (faceVisible (faces[i]))
                order.push_back ({ dr3d::dot (facePt (faces[i], 0.5f, 0.5f) - cam.pos, cam.fwd), i });
        std::sort (order.begin(), order.end(), [] (const auto& a, const auto& b) { return a.first > b.first; });

        const float cell = std::max (1.2f, std::max ({ W, D, H }) / 14.0f);
        const float coverage = std::clamp (rp.absorb * 0.014f, 0.0f, 0.95f);

        for (const auto& o : order)
        {
            const auto& f = faces[o.second];
            const float shade = 0.5f + 0.5f * std::max (0.0f, dr3d::dot (f.n, lightDir));
            const juce::Colour base = (o.second == 1) ? juce::Colour (0xff3a3f4a) : juce::Colour (0xff59606e);
            g.setColour (shadeColour (base, shade));
            fillPoly (g, cam, { facePt (f, 0, 0), facePt (f, 1, 0), facePt (f, 1, 1), facePt (f, 0, 1) });

            const int nu = std::max (2, (int) std::lround (dr3d::length (f.u) / cell));
            const int nv = std::max (2, (int) std::lround (dr3d::length (f.v) / cell));
            for (int i = 0; i < nu; ++i)
                for (int j = 0; j < nv; ++j)
                {
                    const float s0 = (float) i / (float) nu, s1 = (float) (i + 1) / (float) nu;
                    const float t0 = (float) j / (float) nv, t1 = (float) (j + 1) / (float) nv;
                    if (hash01 (o.second, i, j) < coverage)
                    {
                        // absorber panel
                        const float ds = (s1 - s0) * 0.1f, dt = (t1 - t0) * 0.1f;
                        g.setColour (shadeColour (juce::Colour (0xff1b1e24), shade + 0.2f));
                        fillPoly (g, cam, { facePt (f, s0 + ds, t0 + dt), facePt (f, s1 - ds, t0 + dt),
                                            facePt (f, s1 - ds, t1 - dt), facePt (f, s0 + ds, t1 - dt) });
                        g.setColour (juce::Colours::white.withAlpha (0.10f));
                        g.strokePath (polyPath (cam, { facePt (f, s0 + ds, t0 + dt), facePt (f, s1 - ds, t0 + dt),
                                                       facePt (f, s1 - ds, t1 - dt), facePt (f, s0 + ds, t1 - dt) }),
                                      juce::PathStrokeType (1.0f));
                    }
                    else
                    {
                        g.setColour (juce::Colours::black.withAlpha (0.14f));
                        g.strokePath (polyPath (cam, { facePt (f, s0, t0), facePt (f, s1, t0), facePt (f, s1, t1),
                                                       facePt (f, s0, t1) }),
                                      juce::PathStrokeType (1.0f));
                    }
                }
        }
    }

    // soft shadow of the kit on the floor
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillPath (circlePath (cam, K, { 0.0f, 0.0f, 1.0f }, 1.0f, 36));
    }

    // ---------- reflection paths (direct + first order, all six surfaces) ----------
    const float micXm[2] = { clampFrac (rp.micX[0]) * W, clampFrac (rp.micX[1]) * W };
    const float micYm[2] = { clampFrac (rp.micY[0]) * D, clampFrac (rp.micY[1]) * D };
    const juce::Colour micCol[2] = { theme::accent, theme::orange };

    {
        const int axisOf[6] = { 0, 0, 1, 1, 2, 2 };
        const float planeAt[6] = { 0.0f, W, 0.0f, D, 0.0f, H };
        for (int m = 0; m < 2; ++m)
        {
            const Vec3 M { micXm[m], micYm[m], mz };
            g.setColour (micCol[m].withAlpha (0.45f));
            line3 (g, cam, S, M, 1.2f);

            for (int w = 0; w < 6; ++w)
            {
                Vec3 I = S;
                const float val = 2.0f * planeAt[w] - dr3d::comp (S, axisOf[w]);
                if (axisOf[w] == 0) I.x = val;
                else if (axisOf[w] == 1) I.y = val;
                else I.z = val;

                const float den = dr3d::comp (M, axisOf[w]) - dr3d::comp (I, axisOf[w]);
                if (std::abs (den) < 1.0e-4f)
                    continue;
                const float t = (planeAt[w] - dr3d::comp (I, axisOf[w])) / den;
                if (t <= 0.0f || t >= 1.0f)
                    continue;
                const Vec3 hit = dr3d::lerp (I, M, t);
                g.setColour (micCol[m].withAlpha (0.28f));
                line3 (g, cam, S, hit, 1.0f);
                line3 (g, cam, hit, M, 1.0f);
            }
        }
    }

    // ---------- objects: drum kit, stands, microphones (painter's algorithm) ----------
    std::vector<Obj> objs;
    auto addObj = [&] (Vec3 ref, std::function<void()> fn) {
        objs.push_back ({ dr3d::dot (ref - cam.pos, cam.fwd), std::move (fn) });
    };

    const juce::Colour shellRed (0xff9e1f2c), chrome (0xffc3c8d2), headWhite (0xffe9ecef),
        headBlack (0xff16181c), gold (0xffcaa23c), goldLight (0xffe3c566), steel (0xff8d94a1);
    auto at = [&] (float x, float y, float z) { return K + Vec3 { x, y, z }; };

    auto stand = [&] (Vec3 top, float legSpread, float legTop) {
        g.setColour (steel);
        line3 (g, cam, { top.x, top.y, 0.0f }, top, 2.0f);
        for (int k = 0; k < 3; ++k)
        {
            const float a = 2.0f * kPi * (float) k / 3.0f + 0.5f;
            line3 (g, cam, { top.x, top.y, legTop },
                   { top.x + legSpread * std::cos (a), top.y + legSpread * std::sin (a), 0.0f }, 1.6f);
        }
    };

    // bass drum (faces +y, towards the microphones)
    addObj (at (0.0f, 0.1f, 0.3f), [&] {
        const Vec3 kc = at (0.0f, 0.10f, 0.30f);
        drawCylinder (g, cam, kc, { 0, 1, 0 }, 0.28f, 0.42f, shellRed, headBlack, headWhite, chrome, true);
        const Vec3 front = kc + Vec3 { 0, 1, 0 } * 0.21f;
        if (dr3d::dot (Vec3 { 0, 1, 0 }, cam.pos - front) > 0.0f)
        {
            g.setColour (headWhite.withAlpha (0.85f));
            g.strokePath (circlePath (cam, front + Vec3 { 0, 0.002f, 0 }, { 0, 1, 0 }, 0.09f),
                          juce::PathStrokeType (1.6f));
        }
    });

    // snare
    addObj (at (-0.15f, -0.42f, 0.62f), [&] {
        stand (at (-0.15f, -0.42f, 0.54f), 0.28f, 0.3f);
        drawCylinder (g, cam, at (-0.15f, -0.42f, 0.62f), { 0, 0, 1 }, 0.17f, 0.15f, chrome, headWhite,
                      headBlack, chrome, true);
    });

    // rack toms
    addObj (at (-0.17f, 0.04f, 0.80f), [&] {
        drawCylinder (g, cam, at (-0.17f, 0.04f, 0.80f), { 0, -0.28f, 1 }, 0.15f, 0.20f, shellRed, headWhite,
                      headWhite, chrome, true);
    });
    addObj (at (0.17f, 0.04f, 0.82f), [&] {
        drawCylinder (g, cam, at (0.17f, 0.04f, 0.82f), { 0, -0.28f, 1 }, 0.17f, 0.22f, shellRed, headWhite,
                      headWhite, chrome, true);
    });

    // floor tom with legs
    addObj (at (0.58f, -0.22f, 0.50f), [&] {
        g.setColour (steel);
        for (int k = 0; k < 3; ++k)
        {
            const float a = 2.0f * kPi * (float) k / 3.0f + 0.4f;
            line3 (g, cam, at (0.58f + 0.18f * std::cos (a), -0.22f + 0.18f * std::sin (a), 0.34f),
                   at (0.58f + 0.21f * std::cos (a), -0.22f + 0.21f * std::sin (a), 0.0f), 2.2f);
        }
        drawCylinder (g, cam, at (0.58f, -0.22f, 0.50f), { 0, 0, 1 }, 0.20f, 0.38f, shellRed, headWhite,
                      headBlack, chrome, true);
    });

    // cymbals
    auto cymbal = [&] (Vec3 c, Vec3 tilt, float r) {
        drawCylinder (g, cam, c, tilt, r, 0.012f, gold, goldLight, gold, goldLight, false);
        g.setColour (shadeColour (gold, 0.6f));
        g.fillPath (circlePath (cam, c + dr3d::normalize (tilt) * 0.008f, tilt, r * 0.18f));
    };
    addObj (at (-0.62f, -0.12f, 0.95f), [&] {
        stand (at (-0.62f, -0.12f, 0.93f), 0.26f, 0.4f);
        cymbal (at (-0.62f, -0.12f, 0.93f), { 0, 0, 1 }, 0.18f);
        cymbal (at (-0.62f, -0.12f, 0.96f), { 0, 0, 1 }, 0.18f);
    });
    addObj (at (-0.42f, 0.16f, 1.38f), [&] {
        stand (at (-0.42f, 0.16f, 1.37f), 0.3f, 0.6f);
        cymbal (at (-0.42f, 0.16f, 1.38f), { 0.1f, -0.2f, 1 }, 0.22f);
    });
    addObj (at (0.62f, 0.10f, 1.22f), [&] {
        stand (at (0.62f, 0.10f, 1.21f), 0.3f, 0.55f);
        cymbal (at (0.62f, 0.10f, 1.22f), { -0.1f, -0.15f, 1 }, 0.26f);
    });

    // stool
    addObj (at (0.0f, -0.78f, 0.5f), [&] {
        g.setColour (steel);
        line3 (g, cam, at (0.0f, -0.78f, 0.0f), at (0.0f, -0.78f, 0.46f), 3.0f);
        drawCylinder (g, cam, at (0.0f, -0.78f, 0.5f), { 0, 0, 1 }, 0.18f, 0.08f, headBlack, headBlack,
                      headBlack, steel, false);
    });

    // microphones on stands
    for (int m = 0; m < 2; ++m)
    {
        const Vec3 M { micXm[m], micYm[m], mz };
        const float phi = rp.micAng[(size_t) m] * (kPi / 180.0f);
        const Vec3 axis { std::sin (phi), -std::cos (phi), 0.0f };
        const juce::Colour c = micCol[m];

        addObj (M, [&, m, M, axis, c] {
            g.setColour (juce::Colours::black.withAlpha (0.3f));
            g.fillPath (circlePath (cam, { M.x, M.y, 0.0f }, { 0, 0, 1 }, 0.4f, 24));

            g.setColour (steel);
            line3 (g, cam, { M.x, M.y, 0.0f }, { M.x, M.y, M.z - 0.05f }, 2.2f);
            for (int k = 0; k < 3; ++k)
            {
                const float a = 2.0f * kPi * (float) k / 3.0f + 0.5f;
                line3 (g, cam, { M.x, M.y, 0.35f }, { M.x + 0.32f * std::cos (a), M.y + 0.32f * std::sin (a), 0.0f },
                       1.6f);
            }

            juce::Path body;
            body.startNewSubPath (pr (cam, M - axis * 0.10f));
            body.lineTo (pr (cam, M + axis * 0.10f));
            g.setColour (c);
            g.strokePath (body, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
            const auto tip = pr (cam, M + axis * 0.10f);
            g.setColour (c.brighter (0.5f));
            g.fillEllipse (tip.x - 4.0f, tip.y - 4.0f, 8.0f, 8.0f);

            const auto lp = pr (cam, M + Vec3 { 0.0f, 0.0f, 0.3f });
            g.setColour (c);
            g.setFont (12.0f);
            g.drawText (m == 0 ? "A" : "B", juce::Rectangle<float> (lp.x - 10.0f, lp.y - 8.0f, 20.0f, 16.0f),
                        juce::Justification::centred, false);
        });
    }

    std::sort (objs.begin(), objs.end(), [] (const Obj& a, const Obj& b) { return a.depth > b.depth; });
    for (auto& o : objs)
        o.draw();

    // ---------- outlines of the walls that face away from the camera ----------
    g.setColour (theme::accent.withAlpha (0.25f));
    for (int i = 1; i < 6; ++i)
        if (! faceVisible (faces[i]))
        {
            const auto& f = faces[i];
            g.strokePath (polyPath (cam, { facePt (f, 0, 0), facePt (f, 1, 0), facePt (f, 1, 1), facePt (f, 0, 1) }),
                          juce::PathStrokeType (1.2f));
        }

    // ---------- microphone pickup patterns (horizontal and vertical section) and aim rings ----------
    for (int m = 0; m < 2; ++m)
    {
        const Vec3 M { micXm[m], micYm[m], mz };
        const float phi = rp.micAng[(size_t) m] * (kPi / 180.0f);
        const Vec3 axis { std::sin (phi), -std::cos (phi), 0.0f };
        const Vec3 perp { std::cos (phi), std::sin (phi), 0.0f };
        const float pa = dr::patternA (rp.pat[(size_t) m]);
        const juce::Colour c = micCol[m];

        auto loop = [&] (const Vec3& second) {
            juce::Path path;
            for (int i = 0; i <= 72; ++i)
            {
                const float th = 2.0f * kPi * (float) i / 72.0f;
                const float rr = std::abs (pa + (1.0f - pa) * std::cos (th)) * patR;
                const auto q = pr (cam, M + (axis * std::cos (th) + second * std::sin (th)) * rr);
                if (i == 0)
                    path.startNewSubPath (q);
                else
                    path.lineTo (q);
            }
            path.closeSubPath();
            return path;
        };

        const auto horiz = loop (perp);
        const auto vert = loop (Vec3 { 0.0f, 0.0f, 1.0f });
        g.setColour (c.withAlpha (0.14f));
        g.fillPath (horiz);
        g.setColour (c.withAlpha (0.85f));
        g.strokePath (horiz, juce::PathStrokeType (1.5f));
        g.setColour (c.withAlpha (0.5f));
        g.strokePath (vert, juce::PathStrokeType (1.2f));

        const auto handle = pr (cam, M + axis * (patR * 1.25f));
        const auto mp = pr (cam, M);
        g.setColour (c.withAlpha (0.5f));
        g.drawLine (juce::Line<float> (mp, handle), 1.0f);
        g.setColour (c);
        g.drawEllipse (handle.x - 6.0f, handle.y - 6.0f, 12.0f, 12.0f, 1.8f);
    }

    // kit label
    {
        const auto lp = pr (cam, K + Vec3 { 0.0f, 0.0f, 1.75f });
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.setFont (11.0f);
        g.drawText ("KIT", juce::Rectangle<float> (lp.x - 20.0f, lp.y - 8.0f, 40.0f, 16.0f),
                    juce::Justification::centred, false);
    }

    // info
    g.setColour (theme::textDim);
    g.setFont (12.0f);
    g.drawText (juce::String (W, 1) + " x " + juce::String (D, 1) + " x " + juce::String (H, 1)
                    + " m    V " + juce::String ((int) std::lround (res.volume)) + " m3    RT60 "
                    + juce::String (res.rt60, 2) + " s",
                juce::Rectangle<float> (bounds.getX() + 14.0f, bounds.getY() + 8.0f, bounds.getWidth() - 28.0f, 18.0f),
                juce::Justification::centredLeft, false);
    g.setFont (11.0f);
    g.drawText ("drag the kit / mics, drag the ring to aim, drag the background to orbit, scroll to zoom",
                juce::Rectangle<float> (bounds.getX() + 14.0f, bounds.getBottom() - 24.0f, bounds.getWidth() - 28.0f, 16.0f),
                juce::Justification::centredLeft, false);

    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);
}

//==============================================================================
int Room3DView::hitTest (const dr3d::Camera& cam, const dr::RoomParams& rp, juce::Point<float> p) const
{
    const float W = rp.W, D = rp.D, H = rp.H;
    const float mz = std::min (1.7f, 0.6f * H);
    const float patR = std::clamp (0.1f * std::max (W, D), 0.7f, 2.2f);

    for (int m = 0; m < 2; ++m)
    {
        const Vec3 M { clampFrac (rp.micX[(size_t) m]) * W, clampFrac (rp.micY[(size_t) m]) * D, mz };
        const float phi = rp.micAng[(size_t) m] * (kPi / 180.0f);
        const Vec3 axis { std::sin (phi), -std::cos (phi), 0.0f };
        if (p.getDistanceFrom (pr (cam, M + axis * (patR * 1.25f))) < 12.0f)
            return 4 + m;
    }
    for (int m = 0; m < 2; ++m)
    {
        const Vec3 M { clampFrac (rp.micX[(size_t) m]) * W, clampFrac (rp.micY[(size_t) m]) * D, mz };
        if (p.getDistanceFrom (pr (cam, M)) < 16.0f)
            return 2 + m;
    }
    const Vec3 K { clampFrac (rp.srcX) * W, clampFrac (rp.srcY) * D, 0.6f };
    if (p.getDistanceFrom (pr (cam, K)) < 46.0f)
        return 1;
    return 0;
}

void Room3DView::setParam (const char* id, float value)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

namespace
{
template <typename Fn>
void forTargetParams (int target, Fn fn)
{
    switch (target)
    {
        case 1: fn ("srcX"); fn ("srcY"); break;
        case 2: fn ("micAx"); fn ("micAy"); break;
        case 3: fn ("micBx"); fn ("micBy"); break;
        case 4: fn ("micAang"); break;
        case 5: fn ("micBang"); break;
        default: break;
    }
}
} // namespace

void Room3DView::mouseDown (const juce::MouseEvent& e)
{
    lastMouse = e.position;
    dragging = true;

    const auto rp = proc.getRoomParams();
    const auto cam = makeCamera (rp);
    dragTarget = hitTest (cam, rp, e.position);

    if (dragTarget >= 1 && dragTarget <= 3)
    {
        const float mz = std::min (1.7f, 0.6f * rp.H);
        const float planeZ = (dragTarget == 1) ? 0.0f : mz;
        float px = 0.0f, py = 0.0f;
        const size_t m = (size_t) (dragTarget - 2);
        const float ox = (dragTarget == 1) ? clampFrac (rp.srcX) * rp.W : clampFrac (rp.micX[m]) * rp.W;
        const float oy = (dragTarget == 1) ? clampFrac (rp.srcY) * rp.D : clampFrac (rp.micY[m]) * rp.D;
        if (cam.rayToPlaneZ (e.position.x, e.position.y, planeZ, px, py))
        {
            grabDX = ox - px;
            grabDY = oy - py;
        }
        else
        {
            grabDX = grabDY = 0.0f;
        }
    }

    forTargetParams (dragTarget, [this] (const char* id) {
        if (auto* p = proc.apvts.getParameter (id))
            p->beginChangeGesture();
    });
}

void Room3DView::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    const auto delta = e.position - lastMouse;
    lastMouse = e.position;

    if (dragTarget == 0)
    {
        yaw -= delta.x * 0.008f;
        pitch = std::clamp (pitch + delta.y * 0.006f, 0.1f, 1.45f);
        repaint();
        return;
    }

    const auto rp = proc.getRoomParams();
    const auto cam = makeCamera (rp);
    const float mz = std::min (1.7f, 0.6f * rp.H);
    float px = 0.0f, py = 0.0f;

    if (dragTarget >= 1 && dragTarget <= 3)
    {
        const float planeZ = (dragTarget == 1) ? 0.0f : mz;
        if (! cam.rayToPlaneZ (e.position.x, e.position.y, planeZ, px, py))
            return;
        const float fx = clampFrac ((px + grabDX) / rp.W);
        const float fy = clampFrac ((py + grabDY) / rp.D);
        if (dragTarget == 1) { setParam ("srcX", fx); setParam ("srcY", fy); }
        else if (dragTarget == 2) { setParam ("micAx", fx); setParam ("micAy", fy); }
        else { setParam ("micBx", fx); setParam ("micBy", fy); }
    }
    else
    {
        if (! cam.rayToPlaneZ (e.position.x, e.position.y, mz, px, py))
            return;
        const size_t m = (size_t) (dragTarget - 4);
        const float mx = clampFrac (rp.micX[m]) * rp.W;
        const float my = clampFrac (rp.micY[m]) * rp.D;
        const float dx = px - mx, dy = py - my;
        if (std::sqrt (dx * dx + dy * dy) > 0.05f)
            setParam (m == 0 ? "micAang" : "micBang", std::atan2 (dx, -dy) * (180.0f / kPi));
    }
}

void Room3DView::mouseUp (const juce::MouseEvent&)
{
    endGestures();
}

void Room3DView::endGestures()
{
    forTargetParams (dragTarget, [this] (const char* id) {
        if (auto* p = proc.apvts.getParameter (id))
            p->endChangeGesture();
    });
    dragTarget = 0;
    dragging = false;
}

void Room3DView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    zoom = std::clamp (zoom * (1.0f + wheel.deltaY * 0.5f), 0.6f, 2.0f);
    repaint();
}
