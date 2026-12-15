#pragma once

#include <algorithm>
#include <cmath>

// Minimal 3D math for the room view (no JUCE dependency).
// World axes match the room parameters: x = width, y = depth, z = height (up).
namespace dr3d
{

struct Vec3
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

inline Vec3 operator+ (Vec3 a, Vec3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator- (Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator* (Vec3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
inline float dot (Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross (Vec3 a, Vec3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float length (Vec3 a) { return std::sqrt (dot (a, a)); }
inline Vec3 normalize (Vec3 a)
{
    const float l = length (a);
    return l > 1.0e-9f ? a * (1.0f / l) : Vec3 {};
}
inline Vec3 lerp (Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
inline float comp (const Vec3& v, int i) { return i == 0 ? v.x : (i == 1 ? v.y : v.z); }

// Orbit camera around the room, perspective projection.
struct Camera
{
    Vec3 pos, fwd, right, up;
    float focal = 1.0f, cx = 0.0f, cy = 0.0f;

    void setup (float W, float D, float H, float yaw, float pitch, float zoom, float vw, float vh)
    {
        const Vec3 target { W * 0.5f, D * 0.5f, H * 0.3f };
        const float R = 0.5f * std::sqrt (W * W + D * D + H * H);
        const float dist = 2.6f * R;
        const float cp = std::cos (pitch), sp = std::sin (pitch);
        const float cyw = std::cos (yaw), syw = std::sin (yaw);

        pos = target + Vec3 { syw * cp, cyw * cp, sp } * dist;
        fwd = { -syw * cp, -cyw * cp, -sp };
        right = { cyw, -syw, 0.0f };
        up = { -syw * sp, -cyw * sp, cp };

        focal = 0.46f * std::min (vw, vh) * zoom * dist / R;
        cx = vw * 0.5f;
        cy = vh * 0.5f;
    }

    bool project (Vec3 p, float& sx, float& sy, float& depth) const
    {
        const Vec3 v = p - pos;
        depth = dot (v, fwd);
        if (depth < 0.05f)
        {
            sx = cx;
            sy = cy;
            return false;
        }
        sx = cx + focal * dot (v, right) / depth;
        sy = cy - focal * dot (v, up) / depth;
        return true;
    }

    // Intersection of the view ray through screen point (sx, sy) with the horizontal plane at height z.
    bool rayToPlaneZ (float sx, float sy, float z, float& x, float& y) const
    {
        const Vec3 d = fwd + right * ((sx - cx) / focal) + up * (-(sy - cy) / focal);
        if (std::abs (d.z) < 1.0e-5f)
            return false;
        const float t = (z - pos.z) / d.z;
        if (t <= 0.0f)
            return false;
        x = pos.x + d.x * t;
        y = pos.y + d.y * t;
        return true;
    }
};

} // namespace dr3d
