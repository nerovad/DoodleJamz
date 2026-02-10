#pragma once

#include "script_types.h"
#include "types.h"
#include <string>
#include <vector>
#include <unordered_map>

class ScriptCompiler {
public:
    // Compile AST nodes into keyframes, writing results into the provided timeline
    ScriptResult compile(const std::vector<ASTNode>& nodes,
                         const std::vector<Pose>& available_poses,
                         std::vector<Keyframe>& out_keyframes);

private:
    int fps_ = 24;
    int total_frames_ = 240;
    int cursor_ = 0;  // current frame position
    std::string last_pose_;
    MouthShape last_mouth_ = MouthShape::Closed;
    std::vector<ScriptError>* errors_ = nullptr;
    const std::vector<Pose>* poses_ = nullptr;
    std::vector<Keyframe>* keyframes_ = nullptr;
    std::unordered_map<std::string, std::vector<ASTNode>> sequences_;

    int time_to_frames(double value, bool is_frames) const;
    void emit_keyframe(const std::string& pose, MouthShape mouth);
    void process_node(const ASTNode& node);
    void process_say(const ASTNode& node);
    void process_seq_invoke(const ASTNode& node);

    bool is_valid_pose(const std::string& name) const;
    std::string available_pose_names() const;

    // Lip-sync engine
    struct PhonemeChunk {
        MouthShape shape;
        int frames;
    };
    std::vector<PhonemeChunk> text_to_phonemes(const std::string& text, double speed) const;
};
