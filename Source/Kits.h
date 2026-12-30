#pragma once
#include "Engine.h"

// 同梱のキットのうち、Factory Kit 以外。面 A だけが違い、面 B〜D は Factory Kit と同じ。
// 音量は、Factory Kit の同じ位置のパッドを基準に、測って合わせた値
namespace rn64
{
struct KitPreset
{
    const char* name;
    float coupling, react, link;
    int roomType; float roomAmount;
    int gateType; float gateTime, human;
    std::array<PadPreset, kBank> bankA;
};

// 1 回叩いて何度も鳴る音。キットには入れず、「Pad...」の「Factory sounds」から好きなパッドに読み込む
inline const std::array<PadPreset, 5>& extraPads()
{
    static const std::array<PadPreset, 5> k { {
        { "Machine Clap", 39, { .tune = 1050, .material = 0.6f, .decay = 0.38f, .tone = 0.65f, .hardness = 0.7f, .position = 0.4f, .mass = 0.6f, .bend = 0, .wires = 0, .level = 1.73f, .pan = 0, .send = 0.5f, .react = 0.3f, .room = 0.5f, .hits = 4, .spread = 31.5f, .air = 1 } },
        { "Crowd Clap", 39, { .tune = 1150, .material = 0.6f, .decay = 0.5f, .tone = 0.67f, .hardness = 0.7f, .position = 0.4f, .mass = 0.6f, .bend = 0, .wires = 0, .level = 1.22f, .pan = 0, .send = 0.5f, .react = 0.3f, .room = 1, .hits = 12, .spread = 45, .air = 1 } },
        { "Machine Flam", 40, { .tune = 420, .material = 0.7f, .decay = 0.11f, .tone = 1, .hardness = 0.78f, .position = 0.55f, .mass = 0.6f, .bend = 0, .wires = 0.5f, .density = 1, .level = 3.83f, .pan = 0, .send = 0.5f, .react = 0.3f, .room = 0.6f, .hits = 4, .spread = 31.5f } },
        { "Loose Flam", 40, { .tune = 300, .material = 1, .decay = 0.1f, .tone = 1, .hardness = 0.88f, .position = 0.6f, .mass = 0.6f, .bend = 0, .wires = 0.4f, .density = 1, .level = 2.29f, .pan = 0, .send = 0.5f, .react = 0.3f, .room = 1, .hits = 7, .spread = 36 } },
        { "Tight Flam", 40, { .tune = 520, .material = 0.6f, .decay = 0.08f, .tone = 1, .hardness = 0.85f, .position = 0.6f, .mass = 0.6f, .bend = 0, .wires = 0.5f, .density = 1, .level = 3.9f, .pan = 0, .send = 0.5f, .react = 0.3f, .room = 0.6f, .hits = 3, .spread = 16 } },
    } };
    return k;
}

inline const std::array<KitPreset, 4>& extraKits()
{
    static const std::array<KitPreset, 4> k { {
        { "Small Jazz", 0.25f, 0.3f, 0.1f, 0, 0.5f, 0, 0.28f, 0.35f, { {
            { "Kick", 36, { .tune = 68, .material = 0, .decay = 0.75f, .tone = 0.3f, .hardness = 0.3f, .position = 0.2f, .mass = 0.2f, .bend = 2.5f, .wires = 0, .tube = 0.2f, .level = 1.86f, .pan = 0, .send = 1, .react = 1 } },
            { "Rim", 37, { .tune = 470, .material = 0.55f, .decay = 0.08f, .tone = 0.75f, .hardness = 0.95f, .position = 0.8f, .mass = 0.5f, .bend = 0, .wires = 0.1f, .level = 2.43f, .pan = -0.1f, .send = 0.6f, .react = 0.4f } },
            { "Snare", 38, { .tune = 228, .material = 0, .decay = 0.4f, .tone = 0.5f, .hardness = 0.6f, .position = 0.28f, .mass = 0.5f, .bend = 0.8f, .wires = 0.42f, .tube = 0.1f, .level = 2, .pan = -0.05f, .send = 1, .react = 0.8f } },
            { "Block", 39, { .tune = 920, .material = 0.35f, .decay = 0.12f, .tone = 0.45f, .hardness = 0.7f, .position = 0.3f, .mass = 0.6f, .bend = 0, .wires = 0, .level = 3.82f, .pan = 0.35f, .send = 0.7f, .react = 0.4f } },
            { "Soft Snare", 40, { .tune = 215, .material = 0, .decay = 0.35f, .tone = 0.45f, .hardness = 0.35f, .position = 0.45f, .mass = 0.5f, .bend = 0.8f, .wires = 0.85f, .level = 2.89f, .pan = 0.05f, .send = 1, .react = 0.8f } },
            { "Floor Tom", 41, { .tune = 98, .material = 0, .decay = 1.3f, .tone = 0.42f, .hardness = 0.45f, .position = 0.28f, .mass = 0.4f, .bend = 1, .wires = 0, .tube = 0.2f, .level = 1.19f, .pan = 0.4f, .send = 1, .react = 0.8f } },
            { "Closed Hat", 42, { .tune = 112, .material = 1, .decay = 0.24f, .tone = 0.95f, .hardness = 0.85f, .position = 0.75f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.75f, .level = 0.934f, .pan = 0.25f, .send = 0.3f, .react = 0 }, 1 },
            { "Low Tom", 43, { .tune = 138, .material = 0, .decay = 1, .tone = 0.42f, .hardness = 0.45f, .position = 0.28f, .mass = 0.4f, .bend = 1, .wires = 0, .tube = 0.2f, .level = 1.51f, .pan = 0.2f, .send = 1, .react = 0.8f } },
            { "Pedal Hat", 44, { .tune = 105, .material = 1, .decay = 0.12f, .tone = 1, .hardness = 0.9f, .position = 0.6f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.9f, .level = 1.03f, .pan = 0.25f, .send = 0.3f, .react = 0 }, 1 },
            { "Mid Tom", 45, { .tune = 178, .material = 0, .decay = 0.85f, .tone = 0.42f, .hardness = 0.45f, .position = 0.28f, .mass = 0.4f, .bend = 1, .wires = 0, .tube = 0.2f, .level = 1.84f, .pan = 0, .send = 1, .react = 0.8f } },
            { "Open Hat", 46, { .tune = 104, .material = 1, .decay = 1.5f, .tone = 0.8f, .hardness = 0.85f, .position = 0.75f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.5f, .level = 0.613f, .pan = 0.25f, .send = 0.6f, .react = 0.2f, .pedal = 1 }, 1 },
            { "High Tom", 47, { .tune = 232, .material = 0, .decay = 0.7f, .tone = 0.42f, .hardness = 0.45f, .position = 0.28f, .mass = 0.4f, .bend = 1, .wires = 0, .tube = 0.2f, .level = 2.36f, .pan = -0.2f, .send = 1, .react = 0.8f } },
            { "Ride Cup", 48, { .tune = 505, .material = 1, .decay = 3, .tone = 0.75f, .hardness = 0.95f, .position = 0.15f, .mass = 0.8f, .bend = 0, .wires = 0, .level = 1.21f, .pan = 0.3f, .send = 1, .react = 0.6f } },
            { "Crash", 49, { .tune = 60, .material = 1, .decay = 3.8f, .tone = 0.62f, .hardness = 0.75f, .position = 0.85f, .mass = 0.5f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.25f, .level = 1.2f, .pan = -0.45f, .send = 0.7f, .react = 0.6f } },
            { "Small Bell", 50, { .tune = 890, .material = 1, .decay = 3, .tone = 0.7f, .hardness = 0.75f, .position = 0.1f, .mass = 0.5f, .bend = 0, .wires = 0, .level = 1.55f, .pan = -0.3f, .send = 1, .react = 0.4f } },
            { "Ride", 51, { .tune = 38, .material = 1, .decay = 8, .tone = 0.6f, .hardness = 0.9f, .position = 0.38f, .mass = 1, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.08f, .level = 0.492f, .pan = 0.45f, .send = 0.6f, .react = 0.1f } },
        } } },
        { "Big Rock", 0.5f, 0.5f, 0.2f, 1, 0.6f, 0, 0.28f, 0.2f, { {
            { "Kick", 36, { .tune = 45, .material = 0, .decay = 0.85f, .tone = 0.3f, .hardness = 0.52f, .position = 0.08f, .mass = 0.15f, .bend = 10, .wires = 0, .tube = 0.3f, .level = 1.2f, .pan = 0, .send = 1, .react = 1 } },
            { "Rim", 37, { .tune = 360, .material = 0.55f, .decay = 0.12f, .tone = 0.75f, .hardness = 0.95f, .position = 0.8f, .mass = 0.5f, .bend = 0, .wires = 0.1f, .level = 2.1f, .pan = -0.1f, .send = 0.6f, .react = 0.4f } },
            { "Snare", 38, { .tune = 168, .material = 0, .decay = 0.6f, .tone = 0.55f, .hardness = 0.85f, .position = 0.28f, .mass = 0.5f, .bend = 2.2f, .wires = 0.65f, .tube = 0.25f, .level = 0.835f, .pan = -0.05f, .send = 1, .react = 0.8f } },
            { "Cowbell", 39, { .tune = 520, .material = 1, .decay = 0.35f, .tone = 0.5f, .hardness = 0.85f, .position = 0.4f, .mass = 0.6f, .bend = 0, .wires = 0, .level = 1.19f, .pan = 0.35f, .send = 0.7f, .react = 0.4f } },
            { "Tight Snare", 40, { .tune = 236, .material = 0.12f, .decay = 0.3f, .tone = 0.6f, .hardness = 0.85f, .position = 0.4f, .mass = 0.5f, .bend = 0.8f, .wires = 0.9f, .level = 1.08f, .pan = 0.05f, .send = 1, .react = 0.8f } },
            { "Floor Tom", 41, { .tune = 56, .material = 0, .decay = 2, .tone = 0.42f, .hardness = 0.62f, .position = 0.22f, .mass = 0.4f, .bend = 4, .wires = 0, .tube = 0.4f, .level = 0.857f, .pan = 0.4f, .send = 1, .react = 0.8f } },
            { "Closed Hat", 42, { .tune = 98, .material = 1, .decay = 0.26f, .tone = 1, .hardness = 1, .position = 0.75f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.85f, .level = 0.755f, .pan = 0.25f, .send = 0.3f, .react = 0 }, 1 },
            { "Low Tom", 43, { .tune = 77, .material = 0, .decay = 1.6f, .tone = 0.42f, .hardness = 0.62f, .position = 0.22f, .mass = 0.4f, .bend = 4, .wires = 0, .tube = 0.4f, .level = 0.928f, .pan = 0.2f, .send = 1, .react = 0.8f } },
            { "Pedal Hat", 44, { .tune = 92, .material = 1, .decay = 0.15f, .tone = 1, .hardness = 0.9f, .position = 0.6f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.9f, .level = 1.07f, .pan = 0.25f, .send = 0.3f, .react = 0 }, 1 },
            { "Mid Tom", 45, { .tune = 102, .material = 0, .decay = 1.3f, .tone = 0.42f, .hardness = 0.62f, .position = 0.22f, .mass = 0.4f, .bend = 4, .wires = 0, .tube = 0.4f, .level = 1.13f, .pan = 0, .send = 1, .react = 0.8f } },
            { "Open Hat", 46, { .tune = 92, .material = 1, .decay = 2, .tone = 0.88f, .hardness = 1, .position = 0.75f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.7f, .level = 0.486f, .pan = 0.25f, .send = 0.6f, .react = 0.2f, .pedal = 1 }, 1 },
            { "High Tom", 47, { .tune = 136, .material = 0, .decay = 1.1f, .tone = 0.42f, .hardness = 0.62f, .position = 0.22f, .mass = 0.4f, .bend = 4, .wires = 0, .tube = 0.4f, .level = 1.47f, .pan = -0.2f, .send = 1, .react = 0.8f } },
            { "Crash 2", 48, { .tune = 62, .material = 1, .decay = 5, .tone = 0.7f, .hardness = 0.95f, .position = 0.85f, .mass = 0.5f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.4f, .level = 0.639f, .pan = 0.45f, .send = 0.7f, .react = 0.6f } },
            { "Crash", 49, { .tune = 44, .material = 1, .decay = 6.5f, .tone = 0.68f, .hardness = 1, .position = 0.85f, .mass = 0.5f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.42f, .level = 0.602f, .pan = -0.45f, .send = 0.7f, .react = 0.6f } },
            { "Ride Cup", 50, { .tune = 470, .material = 1, .decay = 3.5f, .tone = 0.75f, .hardness = 1, .position = 0.15f, .mass = 0.5f, .bend = 0, .wires = 0, .level = 1.29f, .pan = -0.3f, .send = 1, .react = 0.4f } },
            { "Ride", 51, { .tune = 40, .material = 1, .decay = 7, .tone = 0.72f, .hardness = 1, .position = 0.45f, .mass = 1, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.16f, .level = 0.362f, .pan = 0.45f, .send = 0.6f, .react = 0.1f } },
        } } },
        { "Gated 80s", 0.12f, 0.3f, 0.1f, 0, 0.3f, 0, 0.26f, 0.1f, { {
            { "Kick", 36, { .tune = 48, .material = 0, .decay = 0.8f, .tone = 0.12f, .hardness = 0.55f, .position = 0.05f, .mass = 0.15f, .bend = 7, .wires = 0, .tube = 0.35f, .level = 2.14f, .pan = 0, .send = 1, .react = 1 } },
            { "Rim", 37, { .tune = 430, .material = 0.55f, .decay = 0.09f, .tone = 0.75f, .hardness = 0.95f, .position = 0.8f, .mass = 0.5f, .bend = 0, .wires = 0.1f, .level = 2.26f, .pan = -0.1f, .send = 0.6f, .react = 0.4f, .gate = 0.4f } },
            { "Snare", 38, { .tune = 182, .material = 0, .decay = 0.5f, .tone = 0.55f, .hardness = 0.88f, .position = 0.28f, .mass = 0.5f, .bend = 2, .wires = 0.7f, .level = 0.627f, .pan = -0.05f, .send = 1, .react = 0.8f, .room = 0.3f, .gate = 0.7f, .cut = 0.5f } },
            { "Machine Clap", 39, { .tune = 1050, .material = 0.6f, .decay = 0.38f, .tone = 0.65f, .hardness = 0.7f, .position = 0.4f, .mass = 0.6f, .bend = 0, .wires = 0, .level = 1.0f, .pan = 0.35f, .send = 0.5f, .react = 0.3f, .gate = 0.6f, .hits = 4, .spread = 31.5f, .air = 1 } },
            { "Tight Snare", 40, { .tune = 265, .material = 0.12f, .decay = 0.3f, .tone = 0.6f, .hardness = 0.85f, .position = 0.4f, .mass = 0.5f, .bend = 0.8f, .wires = 0.9f, .level = 1.02f, .pan = 0.05f, .send = 1, .react = 0.8f, .room = 0.3f, .gate = 0.6f, .cut = 0.5f } },
            { "Floor Tom", 41, { .tune = 72, .material = 0, .decay = 1.5f, .tone = 0.36f, .hardness = 0.62f, .position = 0.22f, .mass = 0.4f, .bend = 5, .wires = 0, .tube = 0.35f, .level = 0.933f, .pan = 0.4f, .send = 1, .react = 0.8f, .room = 0.3f, .gate = 0.65f, .cut = 0.5f } },
            { "Closed Hat", 42, { .tune = 150, .material = 1, .decay = 0.15f, .tone = 1, .hardness = 1, .position = 0.75f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.75f, .level = 1.18f, .pan = 0.25f, .send = 0.3f, .react = 0 }, 1 },
            { "Low Tom", 43, { .tune = 100, .material = 0, .decay = 1.2f, .tone = 0.36f, .hardness = 0.62f, .position = 0.22f, .mass = 0.4f, .bend = 5, .wires = 0, .tube = 0.35f, .level = 1.07f, .pan = 0.2f, .send = 1, .react = 0.8f, .room = 0.3f, .gate = 0.65f, .cut = 0.5f } },
            { "Pedal Hat", 44, { .tune = 140, .material = 1, .decay = 0.1f, .tone = 1, .hardness = 0.9f, .position = 0.6f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.9f, .level = 1.63f, .pan = 0.25f, .send = 0.3f, .react = 0 }, 1 },
            { "Mid Tom", 45, { .tune = 134, .material = 0, .decay = 1, .tone = 0.36f, .hardness = 0.62f, .position = 0.22f, .mass = 0.4f, .bend = 5, .wires = 0, .tube = 0.35f, .level = 1.36f, .pan = 0, .send = 1, .react = 0.8f, .room = 0.3f, .gate = 0.65f, .cut = 0.5f } },
            { "Open Hat", 46, { .tune = 140, .material = 1, .decay = 1, .tone = 0.86f, .hardness = 1, .position = 0.75f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.6f, .level = 0.652f, .pan = 0.25f, .send = 0.6f, .react = 0.2f, .pedal = 1 }, 1 },
            { "High Tom", 47, { .tune = 176, .material = 0, .decay = 0.9f, .tone = 0.36f, .hardness = 0.62f, .position = 0.22f, .mass = 0.4f, .bend = 5, .wires = 0, .tube = 0.35f, .level = 1.93f, .pan = -0.2f, .send = 1, .react = 0.8f, .room = 0.3f, .gate = 0.65f, .cut = 0.5f } },
            { "Splash", 48, { .tune = 92, .material = 1, .decay = 1.3f, .tone = 0.75f, .hardness = 0.95f, .position = 0.85f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.4f, .level = 1.06f, .pan = 0.3f, .send = 1, .react = 0.6f } },
            { "Crash", 49, { .tune = 58, .material = 1, .decay = 3.5f, .tone = 0.72f, .hardness = 0.9f, .position = 0.85f, .mass = 0.5f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.4f, .level = 0.829f, .pan = -0.45f, .send = 0.7f, .react = 0.6f } },
            { "Cowbell", 50, { .tune = 560, .material = 1, .decay = 0.3f, .tone = 0.5f, .hardness = 0.85f, .position = 0.4f, .mass = 0.5f, .bend = 0, .wires = 0, .level = 3.2f, .pan = -0.3f, .send = 1, .react = 0.4f } },
            { "Ride", 51, { .tune = 48, .material = 1, .decay = 4.5f, .tone = 0.74f, .hardness = 1, .position = 0.45f, .mass = 1, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.12f, .level = 0.385f, .pan = 0.45f, .send = 0.6f, .react = 0.1f } },
        } } },
        { "Metal Room", 0.75f, 0.7f, 0.4f, 1, 0.5f, 0, 0.28f, 0.15f, { {
            { "Low Plate", 36, { .tune = 46, .material = 1, .decay = 1.1f, .tone = 0.25f, .hardness = 0.38f, .position = 0.1f, .mass = 0.25f, .bend = 5, .wires = 0, .tube = 0.25f, .level = 3.52f, .pan = 0, .send = 1, .react = 1 } },
            { "Tick", 37, { .tune = 900, .material = 1, .decay = 0.12f, .tone = 0.8f, .hardness = 0.95f, .position = 0.8f, .mass = 0.5f, .bend = 0, .wires = 0.1f, .level = 2.57f, .pan = -0.1f, .send = 0.6f, .react = 0.4f } },
            { "Rattle Plate", 38, { .tune = 205, .material = 1, .decay = 0.5f, .tone = 0.75f, .hardness = 0.9f, .position = 0.35f, .mass = 0.5f, .bend = 0.5f, .wires = 0.55f, .level = 1.13f, .pan = -0.05f, .send = 1, .react = 0.8f } },
            { "Anvil", 39, { .tune = 780, .material = 1, .decay = 0.9f, .tone = 0.92f, .hardness = 1, .position = 0.6f, .mass = 1.2f, .bend = 0, .wires = 0, .level = 0.575f, .pan = 0.35f, .send = 0.7f, .react = 0.4f } },
            { "Tin", 40, { .tune = 330, .material = 0.9f, .decay = 0.28f, .tone = 0.8f, .hardness = 0.95f, .position = 0.4f, .mass = 0.5f, .bend = 0.8f, .wires = 0.35f, .level = 2.89f, .pan = 0.05f, .send = 1, .react = 0.8f } },
            { "Floor Tank", 41, { .tune = 68, .material = 0.92f, .decay = 2.6f, .tone = 0.55f, .hardness = 0.55f, .position = 0.25f, .mass = 0.4f, .bend = 1, .wires = 0, .tube = 0.45f, .level = 1.27f, .pan = 0.4f, .send = 1, .react = 0.8f } },
            { "Closed Hat", 42, { .tune = 150, .material = 1, .decay = 0.2f, .tone = 1, .hardness = 1, .position = 0.75f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.75f, .level = 0.962f, .pan = 0.25f, .send = 0.3f, .react = 0 }, 1 },
            { "Low Tank", 43, { .tune = 104, .material = 0.92f, .decay = 2, .tone = 0.55f, .hardness = 0.55f, .position = 0.25f, .mass = 0.4f, .bend = 1, .wires = 0, .tube = 0.45f, .level = 1.16f, .pan = 0.2f, .send = 1, .react = 0.8f } },
            { "Pedal Hat", 44, { .tune = 128, .material = 1, .decay = 0.12f, .tone = 1, .hardness = 0.9f, .position = 0.6f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.9f, .level = 1.35f, .pan = 0.25f, .send = 0.3f, .react = 0 }, 1 },
            { "Mid Tank", 45, { .tune = 142, .material = 0.92f, .decay = 1.7f, .tone = 0.55f, .hardness = 0.55f, .position = 0.25f, .mass = 0.4f, .bend = 1, .wires = 0, .tube = 0.45f, .level = 1.2f, .pan = 0, .send = 1, .react = 0.8f } },
            { "Open Hat", 46, { .tune = 134, .material = 1, .decay = 1.6f, .tone = 0.86f, .hardness = 1, .position = 0.75f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.5f, .level = 0.527f, .pan = 0.25f, .send = 0.6f, .react = 0.2f, .pedal = 1 }, 1 },
            { "High Tank", 47, { .tune = 196, .material = 0.92f, .decay = 1.4f, .tone = 0.55f, .hardness = 0.55f, .position = 0.25f, .mass = 0.4f, .bend = 1, .wires = 0, .tube = 0.45f, .level = 1.38f, .pan = -0.2f, .send = 1, .react = 0.8f } },
            { "Long Plate", 48, { .tune = 155, .material = 1, .decay = 5, .tone = 0.7f, .hardness = 0.8f, .position = 0.55f, .mass = 0.4f, .bend = 0, .wires = 0, .level = 1.1f, .pan = 0.3f, .send = 1, .react = 0.6f } },
            { "China", 49, { .tune = 62, .material = 1, .decay = 2.6f, .tone = 0.8f, .hardness = 1, .position = 0.9f, .mass = 0.4f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.5f, .level = 0.718f, .pan = -0.45f, .send = 0.7f, .react = 0.6f } },
            { "Bell", 50, { .tune = 612, .material = 1, .decay = 6, .tone = 0.7f, .hardness = 0.75f, .position = 0.1f, .mass = 0.5f, .bend = 0, .wires = 0, .level = 1.91f, .pan = -0.3f, .send = 1, .react = 0.4f } },
            { "Tam-Tam", 51, { .tune = 33, .material = 1, .decay = 8, .tone = 0.6f, .hardness = 0.6f, .position = 0.45f, .mass = 0.8f, .bend = 0, .wires = 0, .density = 1, .shimmer = 0.3f, .level = 0.752f, .pan = 0.45f, .send = 0.6f, .react = 0.1f } },
        } } },
    } };
    return k;
}
} // namespace rn64
