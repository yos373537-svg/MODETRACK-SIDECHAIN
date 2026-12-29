#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace mt {

// Volume curve: x = position in the cycle (0..1), y = gain (0..1).
// Fixed capacity, so copying it on the audio thread never allocates.
struct Curve
{
    static constexpr int maxPoints = 16;
    struct Point { float x = 0, y = 1; };

    std::array<Point, maxPoints> p {{ {0.0f, 1.0f}, {0.5f, 0.17f}, {1.0f, 1.0f} }};
    int n = 3;

    // slope 0 = straight lines, 0.5 = smooth S, 1 = steep S
    static float shape (float t, float slope) noexcept
    {
        const float s = t * t * (3.0f - 2.0f * t);
        if (slope <= 0.5f)
            return t + (s - t) * slope * 2.0f;
        const float steep = s * s * (3.0f - 2.0f * s);
        return s + (steep - s) * (slope - 0.5f) * 2.0f;
    }

    float valueAt (float x, float slope) const noexcept
    {
        if (x <= p[0].x) return p[0].y;
        for (int i = 1; i < n; ++i)
            if (x <= p[(size_t) i].x)
            {
                const auto a = p[(size_t) i - 1], b = p[(size_t) i];
                const float w = b.x - a.x;
                if (w <= 1.0e-6f) return b.y;
                return a.y + (b.y - a.y) * shape ((x - a.x) / w, slope);
            }
        return p[(size_t) n - 1].y;
    }

    // Deepest point: this is what lands on the beat or on the trigger.
    float anchor() const noexcept
    {
        int best = 0;
        for (int i = 1; i < n; ++i)
            if (p[(size_t) i].y < p[(size_t) best].y) best = i;
        const float x = p[(size_t) best].x;
        return x >= 0.999f ? 0.0f : x;
    }

    // Forces a valid curve: 2..16 points, sorted, endpoints at x = 0 and 1.
    void sanitise() noexcept
    {
        n = std::clamp (n, 2, maxPoints);
        for (int i = 0; i < n; ++i)
        {
            auto& q = p[(size_t) i];
            q.x = std::isfinite (q.x) ? std::clamp (q.x, 0.0f, 1.0f) : 0.0f;
            q.y = std::isfinite (q.y) ? std::clamp (q.y, 0.0f, 1.0f) : 1.0f;
        }
        std::stable_sort (p.begin(), p.begin() + n, [] (Point a, Point b) { return a.x < b.x; });
        p[0].x = 0.0f;
        p[(size_t) n - 1].x = 1.0f;
    }
};

} // namespace mt
