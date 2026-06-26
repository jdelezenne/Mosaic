#pragma once

#include <numbers>
#include <type_traits>

namespace Mosaic::MathUtilities
{
    // Mathematical constants using C++20 high precision
    constexpr float Pi = std::numbers::pi_v<float>;
    constexpr float Pi2 = Pi / 2.0f; // π/2 (90 degrees)
    constexpr float Pi4 = Pi / 4.0f; // π/4 (45 degrees)
    constexpr float Tau = 2.0f * Pi; // 2π (360 degrees)

    // Common degree/radian conversions
    constexpr float DegToRad = Pi / 180.0f;
    constexpr float RadToDeg = 180.0f / Pi;

    // Convenience functions for common angle conversions
    constexpr float degreesToRadians(float degrees)
    {
        return degrees * DegToRad;
    }

    constexpr float radiansToDegrees(float radians)
    {
        return radians * RadToDeg;
    }

    /// Clamp a value between a minimum and maximum (mixed types), returns the clamped value.
    template <typename V, typename L, typename H>
    constexpr std::common_type_t<V, L, H> clamp(V const& value, L const& minValue, H const& maxValue)
    {
        using C = std::common_type_t<V, L, H>;
        C v = static_cast<C>(value);
        C lo = static_cast<C>(minValue);
        C hi = static_cast<C>(maxValue);
        return v < lo ? lo : (v > hi ? hi : v);
    }

    /// Clamp a value in-place (mixed types), writes the clamped result back to value.
    template <typename V, typename L, typename H>
    constexpr void clamp(V& value, L const& minValue, H const& maxValue)
    {
        value = clamp(static_cast<V const&>(value), minValue, maxValue);
    }
}
