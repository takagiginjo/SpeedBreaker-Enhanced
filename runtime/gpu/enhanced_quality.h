// SpeedBreaker Enhanced experimental helpers. GPL-3.0-or-later (see COPYING).
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <initializer_list>

namespace gpu::enhanced {
inline constexpr uint32_t kGuestCubeFace = 256;
inline constexpr uint32_t kVectorSamples = 32;
inline constexpr float kDefaultShutter = 0.5f;

// Host-only resolution; never use this to change guest EDRAM addressing.
inline bool ParseCubeFace(const char* value, uint32_t& face) {
    if (!value) return false;
    for (uint32_t candidate : {256u, 512u, 1024u}) {
        const char* name = candidate == 256 ? "256" : candidate == 512 ? "512" : "1024";
        if (!std::strcmp(value, name)) { face = candidate; return true; }
    }
    return false;
}
constexpr uint32_t CubeScale(uint32_t face) {
    return face == 512 ? 2u : face == 1024 ? 4u : 1u;
}
constexpr uint64_t CubePixels(uint32_t face) {
    return uint64_t(face) * face * 6u;
}
struct Clip { float x, y, w; };
struct Velocity { float x, y; };
// NDC displacement in UV units; caller supplies consistent Vulkan clip
// convention, unjittered transforms and valid previous-frame object identity.
inline Velocity MotionUv(Clip current, Clip previous) {
    if (!std::isfinite(current.w) || !std::isfinite(previous.w) ||
        current.w <= 1e-6f || previous.w <= 1e-6f) return {};
    const float x = 0.5f * (current.x/current.w - previous.x/previous.w);
    const float y = 0.5f * (current.y/current.w - previous.y/previous.w);
    return std::isfinite(x) && std::isfinite(y) ? Velocity{x,y} : Velocity{};
}
}
