#pragma once

#include "Constants.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace Physics
{
    /** A point in a cabinet's own frame, metres: `x` across its front (0 on its centre line), `y`
        out of its front (0 halfway through its depth, the front at `+depth / 2`, the back at
        `-depth / 2`), `z` up from the floor it stands on. */
    struct BoxPoint
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /** A cabinet as an obstacle: a box standing on the floor, `width` across, `depth` deep and
        `height` tall, in its own frame (`BoxPoint`). Sound cannot go through it or under it. */
    struct BoxObstacle
    {
        float width = 0.78f;
        float depth = 0.36f;
        float height = 0.76f;
    };

    /** The way a sound takes from one point to another with the box in between: how long it is, and
        the last point it turns at before it arrives -- an edge of the box -- or where it started,
        when nothing was in the way. The arrival point is what a microphone's pattern is judged
        against: a sound that came round the side arrives from the side. */
    struct BoxPath
    {
        float length = 0.0f;
        float straight = 0.0f;
        BoxPoint arrivesFrom;

        /** How much longer the way round is than the straight line, metres: nothing in clear air. */
        float detour() const noexcept { return juce::jmax (0.0f, length - straight); }
    };

    namespace detail
    {
        /** Whether the segment from `a` to `b` passes through the box's inside (Kay and Kajiya's
            slabs), the faces themselves not counted: a point just off a face looking away from it is
            in clear air. */
        inline bool crossesBox (const BoxPoint& a, const BoxPoint& b, const BoxObstacle& box) noexcept
        {
            constexpr auto inset = 1.0e-4f;
            auto enter = 0.0f, leave = 1.0f;

            const auto slab = [&] (float from, float along, float low, float high)
            {
                if (std::abs (along) < 1.0e-9f)
                    return from > low && from < high;

                auto t0 = (low - from) / along, t1 = (high - from) / along;

                if (t0 > t1)
                    std::swap (t0, t1);

                enter = juce::jmax (enter, t0);
                leave = juce::jmin (leave, t1);
                return enter < leave;
            };

            return slab (a.x, b.x - a.x, -0.5f * box.width + inset, 0.5f * box.width - inset)
                && slab (a.y, b.y - a.y, -0.5f * box.depth + inset, 0.5f * box.depth - inset)
                && slab (a.z, b.z - a.z, inset, box.height - inset);
        }

        struct Point2
        {
            float u = 0.0f;
            float v = 0.0f;
        };

        struct Wrap
        {
            float length = std::numeric_limits<float>::max();
            Point2 arrivesFrom;
            float before = 0.0f;   // the length up to `arrivesFrom`
        };

        /** The taut string from `p` to `q` round a convex quadrilateral `corners` that lies between
            them: the convex hull of the six points has both on it, and the shorter of its two arcs
            between them is the way round. */
        inline Wrap wrapRound (Point2 p, Point2 q, const std::array<Point2, 4>& corners) noexcept
        {
            constexpr int count = 6;
            std::array<Point2, count> points { p, q, corners[0], corners[1], corners[2], corners[3] };
            std::array<int, count> order { 0, 1, 2, 3, 4, 5 };

            std::sort (order.begin(), order.end(), [&points] (int a, int b)
            {
                const auto& pa = points[(size_t) a];
                const auto& pb = points[(size_t) b];
                return pa.u < pb.u || (juce::exactlyEqual (pa.u, pb.u) && pa.v < pb.v);
            });

            const auto cross = [&points] (int o, int a, int b)
            {
                const auto& po = points[(size_t) o];
                const auto& pa = points[(size_t) a];
                const auto& pb = points[(size_t) b];
                return (pa.u - po.u) * (pb.v - po.v) - (pa.v - po.v) * (pb.u - po.u);
            };

            // Andrew's monotone chain, counter-clockwise, by index.
            std::array<int, 2 * count> hull {};
            auto size = 0;

            for (int i = 0; i < count; ++i)
            {
                while (size >= 2 && cross (hull[(size_t) size - 2], hull[(size_t) size - 1], order[(size_t) i]) <= 0.0f)
                    --size;
                hull[(size_t) size++] = order[(size_t) i];
            }

            for (int i = count - 2, lower = size + 1; i >= 0; --i)
            {
                while (size >= lower && cross (hull[(size_t) size - 2], hull[(size_t) size - 1], order[(size_t) i]) <= 0.0f)
                    --size;
                hull[(size_t) size++] = order[(size_t) i];
            }

            --size;   // the last is the first again

            auto from = -1, to = -1;

            for (int i = 0; i < size; ++i)
            {
                if (hull[(size_t) i] == 0) from = i;
                if (hull[(size_t) i] == 1) to = i;
            }

            Wrap best;

            if (from < 0 || to < 0)
                return best;

            const auto distance = [&points] (int a, int b)
            {
                const auto& pa = points[(size_t) a];
                const auto& pb = points[(size_t) b];
                return std::hypot (pb.u - pa.u, pb.v - pa.v);
            };

            // Both ways round the hull, from p to q.
            for (const auto step : { 1, size - 1 })
            {
                Wrap wrap;
                wrap.length = 0.0f;
                auto at = from;

                while (at != to)
                {
                    const auto next = (at + step) % size;

                    if (next == to)
                    {
                        wrap.arrivesFrom = points[(size_t) hull[(size_t) at]];
                        wrap.before = wrap.length;
                    }

                    wrap.length += distance (hull[(size_t) at], hull[(size_t) next]);
                    at = next;
                }

                if (wrap.length < best.length)
                    best = wrap;
            }

            return best;
        }
    }

    /** The shortest way from `from` to `to`, both outside `box`, the box in its own frame: the
        straight line if the box is not in the way, otherwise the shorter of the way round its sides
        (as a string pulled taut round it, the height changing evenly along it) and the way over its
        top. Never under it: it stands on the floor.

        A sound that goes round the cabinet is later than one that does not, by the length of the
        detour, and duller, because only what is long against the box bends round it
        (`diffractionCornerHz`). */
    inline BoxPath pathRoundBox (const BoxPoint& from, const BoxPoint& to, const BoxObstacle& box) noexcept
    {
        BoxPath path;
        path.straight = std::sqrt ((to.x - from.x) * (to.x - from.x) + (to.y - from.y) * (to.y - from.y)
                                   + (to.z - from.z) * (to.z - from.z));
        path.length = path.straight;
        path.arrivesFrom = from;

        if (! detail::crossesBox (from, to, box))
            return path;

        const auto halfW = 0.5f * box.width, halfD = 0.5f * box.depth;
        auto best = std::numeric_limits<float>::max();

        // Round the sides, in plan.
        {
            const auto wrap = detail::wrapRound ({ from.x, from.y }, { to.x, to.y },
                                                 {{ { -halfW, -halfD }, { halfW, -halfD }, { halfW, halfD }, { -halfW, halfD } }});

            if (wrap.length < std::numeric_limits<float>::max())
            {
                const auto rise = to.z - from.z;
                const auto length = std::sqrt (wrap.length * wrap.length + rise * rise);

                if (length < best)
                {
                    best = length;
                    const auto share = wrap.length > 0.0f ? wrap.before / wrap.length : 0.0f;
                    path.arrivesFrom = { wrap.arrivesFrom.u, wrap.arrivesFrom.v, from.z + share * rise };
                }
            }
        }

        // Over the top, in the vertical plane through the two points: the box is where the line
        // between them crosses its footprint, from the floor to its height.
        {
            const auto dx = to.x - from.x, dy = to.y - from.y;
            const auto across = std::sqrt (dx * dx + dy * dy);

            if (across > 1.0e-6f)
            {
                auto enter = 0.0f, leave = 1.0f;

                const auto slab = [&] (float start, float along, float low, float high)
                {
                    if (std::abs (along) < 1.0e-9f)
                        return start >= low && start <= high;

                    auto t0 = (low - start) / along, t1 = (high - start) / along;

                    if (t0 > t1)
                        std::swap (t0, t1);

                    enter = juce::jmax (enter, t0);
                    leave = juce::jmin (leave, t1);
                    return enter <= leave;
                };

                if (slab (from.x, dx, -halfW, halfW) && slab (from.y, dy, -halfD, halfD))
                {
                    const auto s0 = enter * across, s1 = leave * across;
                    constexpr auto below = -100.0f;   // the floor: nothing goes under

                    const auto wrap = detail::wrapRound ({ 0.0f, from.z }, { across, to.z },
                                                         {{ { s0, below }, { s1, below }, { s1, box.height }, { s0, box.height } }});

                    if (wrap.length < best)
                    {
                        best = wrap.length;
                        const auto t = wrap.arrivesFrom.u / across;
                        path.arrivesFrom = { from.x + t * dx, from.y + t * dy, wrap.arrivesFrom.v };
                    }
                }
            }
        }

        if (best < std::numeric_limits<float>::max())
            path.length = juce::jmax (path.straight, best);

        return path;
    }

    /** What a sound that has bent round an obstacle keeps of its top: about what is long against
        the detour it took, a corner at `c / 2 detour`. Below it the sound wraps round the cabinet
        nearly whole, which is why the bottom of a cabinet is heard all round it; above it the box
        casts a shadow. An ESTIMATE in its constant, the half-wavelength rule of Fresnel's zones. */
    inline float diffractionCornerHz (float detourM) noexcept
    {
        return detourM > 1.0e-4f ? speedOfSound / (2.0f * detourM) : std::numeric_limits<float>::max();
    }

    /** What a flat radiator of radius `radiusM` keeps of its top at an angle off its axis with
        cosine `cosine`: a piston's beam is 3 dB down where k a sin(theta) is 1.6, a corner at
        `1.6 c / (2 pi a sin theta)`. Behind its plane it is the corner it has side-on, and what
        it loses there is the box's shadow (`diffractionCornerHz`), not its beam. */
    inline float beamCornerHz (float radiusM, float cosine) noexcept
    {
        const auto c = juce::jlimit (-1.0f, 1.0f, cosine);
        const auto sine = c > 0.0f ? std::sqrt (1.0f - c * c) : 1.0f;

        if (sine < 1.0e-4f || radiusM < 1.0e-4f)
            return std::numeric_limits<float>::max();

        return 1.6f * speedOfSound / (2.0f * juce::MathConstants<float>::pi * radiusM * sine);
    }

    /** Corners heard one after another, as one: a chain of gentle low-passes is close to one whose
        corner is the reciprocal of the sum of their reciprocals. */
    inline float seriesCornerHz (float a, float b, float c = std::numeric_limits<float>::max()) noexcept
    {
        return 1.0f / (1.0f / a + 1.0f / b + 1.0f / c);
    }
}
