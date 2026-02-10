#pragma once

#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <SDL.h>
#include <SDL_image.h>

// A single sprite layer (e.g. "head", "torso", "left_arm", "mouth")
struct SpriteLayer {
    std::string name;
    SDL_Texture* texture = nullptr;
    SDL_Rect src_rect = {0, 0, 0, 0};   // region within the texture
    int offset_x = 0;                     // position offset from character origin
    int offset_y = 0;
    float rotation = 0.0f;
    int z_order = 0;                      // draw order (higher = on top)
    bool visible = true;
};

// A named pose: which sprite variant each layer uses + offsets/rotations
struct PoseLayer {
    std::string layer_name;
    std::string variant;    // e.g. "raised", "relaxed" — maps to a texture
    int offset_x = 0;
    int offset_y = 0;
    float rotation = 0.0f;
    bool visible = true;
};

struct Pose {
    std::string name;
    SDL_Keycode shortcut = SDLK_UNKNOWN;  // keyboard shortcut to trigger this pose
    std::vector<PoseLayer> layers;
};

// Mouth shapes for lip-sync — standard phoneme set
enum class MouthShape : int {
    Closed = 0,
    A,      // open wide (ah)
    E,      // slightly open (eh)
    I,      // narrow (ee)
    O,      // round (oh)
    U,      // tight round (oo)
    Smile,
    COUNT
};

inline const char* MouthShapeName(MouthShape shape) {
    switch (shape) {
        case MouthShape::Closed: return "Closed";
        case MouthShape::A:      return "A";
        case MouthShape::E:      return "E";
        case MouthShape::I:      return "I";
        case MouthShape::O:      return "O";
        case MouthShape::U:      return "U";
        case MouthShape::Smile:  return "Smile";
        default:                 return "?";
    }
}

// Reverse lookup: name → MouthShape (returns COUNT if not found)
inline MouthShape MouthShapeFromName(const std::string& name) {
    if (name == "Closed") return MouthShape::Closed;
    if (name == "A")      return MouthShape::A;
    if (name == "E")      return MouthShape::E;
    if (name == "I")      return MouthShape::I;
    if (name == "O")      return MouthShape::O;
    if (name == "U")      return MouthShape::U;
    if (name == "Smile")  return MouthShape::Smile;
    return MouthShape::COUNT;
}

// A single keyframe on the timeline
struct Keyframe {
    int frame = 0;              // frame number on the timeline
    std::string pose_name;      // which pose to use (empty = no change)
    MouthShape mouth = MouthShape::Closed;
};

// Timeline holds all keyframes and playback state
struct Timeline {
    std::vector<Keyframe> keyframes;
    int current_frame = 0;
    int total_frames = 240;     // default 10 seconds at 24fps
    int fps = 24;
    bool playing = false;

    void sort_keyframes() {
        std::sort(keyframes.begin(), keyframes.end(),
            [](const Keyframe& a, const Keyframe& b) {
                return a.frame < b.frame;
            });
    }

    // Find the active keyframe at or before the given frame
    const Keyframe* keyframe_at(int frame) const {
        const Keyframe* result = nullptr;
        for (auto& kf : keyframes) {
            if (kf.frame <= frame) result = &kf;
            else break;
        }
        return result;
    }
};

// A character is a collection of layers + available poses
struct Character {
    std::string name;
    std::vector<SpriteLayer> layers;
    std::vector<Pose> poses;
    std::unordered_map<MouthShape, SDL_Texture*> mouth_textures;
    std::string current_pose;
    MouthShape current_mouth = MouthShape::Closed;
};
