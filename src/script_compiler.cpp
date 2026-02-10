#include "script_compiler.h"
#include <algorithm>
#include <cctype>

int ScriptCompiler::time_to_frames(double value, bool is_frames) const {
    if (is_frames) return static_cast<int>(value);
    return static_cast<int>(value * fps_);
}

bool ScriptCompiler::is_valid_pose(const std::string& name) const {
    for (auto& p : *poses_) {
        if (p.name == name) return true;
    }
    return false;
}

std::string ScriptCompiler::available_pose_names() const {
    std::string result;
    for (size_t i = 0; i < poses_->size(); i++) {
        if (i > 0) result += ", ";
        result += (*poses_)[i].name;
    }
    return result;
}

void ScriptCompiler::emit_keyframe(const std::string& pose, MouthShape mouth) {
    // Merge with existing keyframe at same frame, or create new
    for (auto& kf : *keyframes_) {
        if (kf.frame == cursor_) {
            if (!pose.empty()) kf.pose_name = pose;
            kf.mouth = mouth;
            return;
        }
    }
    Keyframe kf;
    kf.frame = cursor_;
    kf.pose_name = pose.empty() ? last_pose_ : pose;
    kf.mouth = mouth;
    keyframes_->push_back(kf);
}

ScriptResult ScriptCompiler::compile(const std::vector<ASTNode>& nodes,
                                      const std::vector<Pose>& available_poses,
                                      std::vector<Keyframe>& out_keyframes) {
    ScriptResult result;
    fps_ = 24;
    total_frames_ = 240;
    cursor_ = 0;
    last_pose_ = "Idle";
    last_mouth_ = MouthShape::Closed;
    errors_ = &result.errors;
    poses_ = &available_poses;
    keyframes_ = &out_keyframes;
    sequences_.clear();
    out_keyframes.clear();

    // First pass: collect sequence definitions
    for (auto& node : nodes) {
        if (node.type == NodeType::SeqDef) {
            sequences_[node.name] = node.children;
        }
    }

    // Second pass: process all nodes
    for (auto& node : nodes) {
        if (node.type == NodeType::SeqDef) continue; // already handled
        process_node(node);
    }

    // Sort keyframes by frame
    std::sort(out_keyframes.begin(), out_keyframes.end(),
        [](const Keyframe& a, const Keyframe& b) { return a.frame < b.frame; });

    result.fps = fps_;
    result.total_frames = total_frames_;
    return result;
}

void ScriptCompiler::process_node(const ASTNode& node) {
    switch (node.type) {
        case NodeType::Fps:
            fps_ = static_cast<int>(node.time_value);
            if (fps_ < 1) fps_ = 1;
            if (fps_ > 120) fps_ = 120;
            break;

        case NodeType::Length: {
            total_frames_ = time_to_frames(node.time_value, node.is_frames);
            if (total_frames_ < 1) total_frames_ = 1;
            break;
        }

        case NodeType::AbsTime:
            cursor_ = time_to_frames(node.time_value, node.is_frames);
            break;

        case NodeType::RelTime:
            cursor_ += time_to_frames(node.time_value, node.is_frames);
            break;

        case NodeType::Hold:
            cursor_ += time_to_frames(node.time_value, node.is_frames);
            break;

        case NodeType::Pose: {
            if (!is_valid_pose(node.name)) {
                errors_->push_back({node.line, ScriptSeverity::Warning,
                    "Unknown pose '" + node.name + "'. Available: " + available_pose_names()});
            }
            last_pose_ = node.name;
            emit_keyframe(node.name, last_mouth_);
            break;
        }

        case NodeType::Mouth: {
            MouthShape shape = MouthShapeFromName(node.name);
            if (shape == MouthShape::COUNT) {
                errors_->push_back({node.line, ScriptSeverity::Warning,
                    "Unknown mouth shape '" + node.name + "'. Available: Closed, A, E, I, O, U, Smile"});
                shape = MouthShape::Closed;
            }
            last_mouth_ = shape;
            emit_keyframe(last_pose_, shape);
            break;
        }

        case NodeType::Say:
            process_say(node);
            break;

        case NodeType::SeqInvoke:
            process_seq_invoke(node);
            break;

        default:
            break;
    }
}

void ScriptCompiler::process_say(const ASTNode& node) {
    auto chunks = text_to_phonemes(node.text, node.speed);
    for (auto& chunk : chunks) {
        emit_keyframe(last_pose_, chunk.shape);
        cursor_ += chunk.frames;
    }
}

void ScriptCompiler::process_seq_invoke(const ASTNode& node) {
    auto it = sequences_.find(node.name);
    if (it == sequences_.end()) {
        errors_->push_back({node.line, ScriptSeverity::Error,
            "Unknown sequence '" + node.name + "'"});
        return;
    }
    for (auto& child : it->second) {
        process_node(child);
    }
}

// ---- Lip-sync engine ----

static std::string to_lower(const std::string& s) {
    std::string result = s;
    for (auto& c : result) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return result;
}

std::vector<ScriptCompiler::PhonemeChunk> ScriptCompiler::text_to_phonemes(
        const std::string& text, double speed) const {
    std::vector<PhonemeChunk> chunks;
    std::string lower = to_lower(text);
    int base_frames = std::max(1, static_cast<int>(3.0 / speed));

    size_t i = 0;
    while (i < lower.size()) {
        char c = lower[i];

        // Skip non-alpha
        if (!std::isalpha(static_cast<unsigned char>(c))) {
            if (c == ' ' || c == ',' || c == '.' || c == '!' || c == '?') {
                chunks.push_back({MouthShape::Closed, base_frames});
            }
            i++;
            continue;
        }

        // Two-character clusters
        if (i + 1 < lower.size()) {
            std::string pair = lower.substr(i, 2);
            if (pair == "th" || pair == "sh" || pair == "ch") {
                chunks.push_back({MouthShape::E, base_frames});
                i += 2; continue;
            }
            if (pair == "oo" || pair == "ou") {
                chunks.push_back({MouthShape::U, base_frames});
                i += 2; continue;
            }
            if (pair == "oh" || pair == "ow") {
                chunks.push_back({MouthShape::O, base_frames});
                i += 2; continue;
            }
            if (pair == "ee" || pair == "ea") {
                chunks.push_back({MouthShape::I, base_frames});
                i += 2; continue;
            }
        }

        // Single vowels
        switch (c) {
            case 'a': chunks.push_back({MouthShape::A, base_frames}); break;
            case 'e': chunks.push_back({MouthShape::E, base_frames}); break;
            case 'i': chunks.push_back({MouthShape::I, base_frames}); break;
            case 'o': chunks.push_back({MouthShape::O, base_frames}); break;
            case 'u': chunks.push_back({MouthShape::U, base_frames}); break;
            default:
                // Consonant
                chunks.push_back({MouthShape::Closed, base_frames});
                break;
        }
        i++;
    }

    return chunks;
}
