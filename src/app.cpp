#include "app.h"
#include "script_lexer.h"
#include "script_parser.h"
#include "script_compiler.h"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

// Color per pose for placeholder rendering (until real sprites exist)
static SDL_Color PoseColors[] = {
    {100, 150, 255, 255},  // Idle - blue
    {255, 100, 100, 255},  // Wave - red
    {100, 255, 100, 255},  // Point - green
    {255, 255, 100, 255},  // Think - yellow
    {255, 150, 50,  255},  // Shrug - orange
};

bool App::init(SDL_Window* win, SDL_Renderer* ren) {
    window = win;
    renderer = ren;

    // Set up default character with placeholder poses
    character.name = "Character";

    // Create some starter poses mapped to number keys
    Pose idle;   idle.name = "Idle";    idle.shortcut = SDLK_1;
    Pose wave;   wave.name = "Wave";    wave.shortcut = SDLK_2;
    Pose point;  point.name = "Point";  point.shortcut = SDLK_3;
    Pose think;  think.name = "Think";  think.shortcut = SDLK_4;
    Pose shrug;  shrug.name = "Shrug";  shrug.shortcut = SDLK_5;

    character.poses = {idle, wave, point, think, shrug};
    character.current_pose = "Idle";

    // Start with one keyframe at frame 0
    Keyframe kf0;
    kf0.frame = 0;
    kf0.pose_name = "Idle";
    kf0.mouth = MouthShape::Closed;
    timeline.keyframes.push_back(kf0);

    return true;
}

void App::shutdown() {
    // Clean up any loaded textures here when we add sprite loading
}

void App::handle_event(const SDL_Event& event) {
    if (event.type == SDL_QUIT) {
        quit_requested = true;
        return;
    }

    // Let ImGui handle events first — skip our shortcuts if ImGui wants input
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantCaptureKeyboard) return;

    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;

        // Check pose shortcuts
        for (size_t i = 0; i < character.poses.size(); i++) {
            if (key == character.poses[i].shortcut) {
                apply_pose(character.poses[i].name);
                return;
            }
        }

        // Mouth shape shortcuts: Q W E R T Y U
        SDL_Keycode mouth_keys[] = {
            SDLK_q, SDLK_w, SDLK_e, SDLK_r, SDLK_t, SDLK_y, SDLK_u
        };
        for (int i = 0; i < static_cast<int>(MouthShape::COUNT); i++) {
            if (key == mouth_keys[i]) {
                apply_mouth(static_cast<MouthShape>(i));
                return;
            }
        }

        // Transport controls
        switch (key) {
            case SDLK_SPACE:  play_pause(); break;
            case SDLK_RETURN: stop(); break;
            case SDLK_RIGHT:  step_forward(); break;
            case SDLK_LEFT:   step_backward(); break;
            case SDLK_k:      if (!is_script_mode()) add_keyframe(); break;
            case SDLK_DELETE:  if (!is_script_mode()) delete_keyframe_at_cursor(); break;
            case SDLK_F1:     show_shortcuts = !show_shortcuts; break;
            default: break;
        }
    }
}

void App::update() {
    if (timeline.playing) {
        timeline.current_frame++;
        if (timeline.current_frame >= timeline.total_frames) {
            timeline.current_frame = 0; // loop
        }

        // Apply the keyframe at the current position
        const Keyframe* kf = timeline.keyframe_at(timeline.current_frame);
        if (kf) {
            if (!kf->pose_name.empty())
                character.current_pose = kf->pose_name;
            character.current_mouth = kf->mouth;
        }
    }
}

void App::render() {
    // Set up docking layout
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("DockHost", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoDocking);

    ImGuiID dockspace_id = ImGui::GetID("MainDockspace");
    ImGui::DockSpace(dockspace_id, ImVec2(0, 0), ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::End();

    draw_viewport();
    draw_timeline();
    draw_pose_palette();
    draw_mouth_palette();
    draw_script_panel();

    if (show_shortcuts)
        draw_shortcuts_panel();
}

// ---------------------------------------------------------------------------
// UI Panels
// ---------------------------------------------------------------------------

void App::draw_viewport() {
    ImGui::Begin("Viewport");

    ImVec2 size = ImGui::GetContentRegionAvail();
    ImGui::Text("Current Pose: %s", character.current_pose.c_str());
    ImGui::Text("Mouth: %s", MouthShapeName(character.current_mouth));
    ImGui::Separator();

    // Draw a colored rectangle as placeholder for the character
    ImVec2 cursor = ImGui::GetCursorScreenPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    // Find pose color
    SDL_Color col = {100, 150, 255, 255};
    for (size_t i = 0; i < character.poses.size(); i++) {
        if (character.poses[i].name == character.current_pose) {
            col = PoseColors[i % 5];
            break;
        }
    }

    // Body (rectangle)
    float cx = cursor.x + size.x * 0.5f;
    float cy = cursor.y + size.y * 0.4f;
    ImU32 body_col = IM_COL32(col.r, col.g, col.b, 255);

    // Head
    draw_list->AddCircleFilled(ImVec2(cx, cy - 60), 30, body_col);
    // Torso
    draw_list->AddRectFilled(ImVec2(cx - 25, cy - 25), ImVec2(cx + 25, cy + 50), body_col);
    // Arms — vary by pose name for visual feedback
    if (character.current_pose == "Wave") {
        draw_list->AddLine(ImVec2(cx + 25, cy - 10), ImVec2(cx + 70, cy - 60), body_col, 6);
        draw_list->AddLine(ImVec2(cx - 25, cy - 10), ImVec2(cx - 55, cy + 20), body_col, 6);
    } else if (character.current_pose == "Point") {
        draw_list->AddLine(ImVec2(cx + 25, cy - 10), ImVec2(cx + 80, cy - 10), body_col, 6);
        draw_list->AddLine(ImVec2(cx - 25, cy - 10), ImVec2(cx - 55, cy + 20), body_col, 6);
    } else if (character.current_pose == "Think") {
        draw_list->AddLine(ImVec2(cx + 25, cy - 10), ImVec2(cx + 30, cy - 55), body_col, 6);
        draw_list->AddLine(ImVec2(cx - 25, cy - 10), ImVec2(cx - 55, cy + 20), body_col, 6);
    } else if (character.current_pose == "Shrug") {
        draw_list->AddLine(ImVec2(cx + 25, cy - 10), ImVec2(cx + 55, cy - 40), body_col, 6);
        draw_list->AddLine(ImVec2(cx - 25, cy - 10), ImVec2(cx - 55, cy - 40), body_col, 6);
    } else {
        // Idle
        draw_list->AddLine(ImVec2(cx + 25, cy - 10), ImVec2(cx + 55, cy + 20), body_col, 6);
        draw_list->AddLine(ImVec2(cx - 25, cy - 10), ImVec2(cx - 55, cy + 20), body_col, 6);
    }
    // Legs
    draw_list->AddLine(ImVec2(cx - 10, cy + 50), ImVec2(cx - 20, cy + 100), body_col, 6);
    draw_list->AddLine(ImVec2(cx + 10, cy + 50), ImVec2(cx + 20, cy + 100), body_col, 6);

    // Mouth (small shape on head)
    float mouth_y = cy - 50;
    ImU32 mouth_col = IM_COL32(50, 50, 50, 255);
    switch (character.current_mouth) {
        case MouthShape::Closed:
            draw_list->AddLine(ImVec2(cx - 8, mouth_y), ImVec2(cx + 8, mouth_y), mouth_col, 2);
            break;
        case MouthShape::A:
            draw_list->AddCircleFilled(ImVec2(cx, mouth_y), 8, mouth_col);
            break;
        case MouthShape::E:
            draw_list->AddRectFilled(ImVec2(cx - 8, mouth_y - 3), ImVec2(cx + 8, mouth_y + 3), mouth_col);
            break;
        case MouthShape::I:
            draw_list->AddRectFilled(ImVec2(cx - 3, mouth_y - 5), ImVec2(cx + 3, mouth_y + 5), mouth_col);
            break;
        case MouthShape::O:
            draw_list->AddCircle(ImVec2(cx, mouth_y), 6, mouth_col, 12, 2);
            break;
        case MouthShape::U:
            draw_list->AddCircle(ImVec2(cx, mouth_y), 4, mouth_col, 12, 2);
            break;
        case MouthShape::Smile:
            draw_list->AddBezierQuadratic(
                ImVec2(cx - 10, mouth_y - 2), ImVec2(cx, mouth_y + 8),
                ImVec2(cx + 10, mouth_y - 2), mouth_col, 2);
            break;
        default: break;
    }

    // Eyes
    draw_list->AddCircleFilled(ImVec2(cx - 10, cy - 68), 3, IM_COL32(50, 50, 50, 255));
    draw_list->AddCircleFilled(ImVec2(cx + 10, cy - 68), 3, IM_COL32(50, 50, 50, 255));

    ImGui::End();
}

void App::draw_timeline() {
    ImGui::Begin("Timeline");

    // Transport controls
    if (ImGui::Button(timeline.playing ? "Pause" : "Play")) play_pause();
    ImGui::SameLine();
    if (ImGui::Button("Stop")) stop();
    ImGui::SameLine();
    if (ImGui::Button("<")) step_backward();
    ImGui::SameLine();
    if (ImGui::Button(">")) step_forward();
    ImGui::SameLine();
    ImGui::Text("Frame: %d / %d", timeline.current_frame, timeline.total_frames);
    ImGui::SameLine();
    ImGui::Text("(%.1fs)", (float)timeline.current_frame / timeline.fps);

    // Frame scrubber
    ImGui::SliderInt("##frame", &timeline.current_frame, 0, timeline.total_frames - 1, "Frame %d");

    // Settings
    ImGui::SliderInt("FPS", &timeline.fps, 1, 60);
    ImGui::SliderInt("Total Frames", &timeline.total_frames, 24, 2400);

    ImGui::Separator();

    // Mode indicator
    if (is_script_mode()) {
        ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "[Script Mode]");
    } else {
        ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "[Manual Mode]");
    }

    // Add keyframe button (disabled in script mode)
    if (is_script_mode()) ImGui::BeginDisabled();
    if (ImGui::Button("Add Keyframe [K]")) add_keyframe();
    ImGui::SameLine();
    if (ImGui::Button("Delete Keyframe [Del]")) delete_keyframe_at_cursor();
    if (is_script_mode()) ImGui::EndDisabled();

    // Draw keyframe markers
    ImGui::Separator();
    ImGui::Text("Keyframes:");

    ImVec2 avail = ImGui::GetContentRegionAvail();
    ImVec2 cursor = ImGui::GetCursorScreenPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    float track_h = 30.0f;
    float track_w = avail.x;

    // Track background
    draw_list->AddRectFilled(cursor, ImVec2(cursor.x + track_w, cursor.y + track_h),
        IM_COL32(40, 40, 40, 255));

    // Playhead
    float playhead_x = cursor.x + (float)timeline.current_frame / timeline.total_frames * track_w;
    draw_list->AddLine(ImVec2(playhead_x, cursor.y), ImVec2(playhead_x, cursor.y + track_h),
        IM_COL32(255, 80, 80, 255), 2.0f);

    // Keyframe diamonds
    for (auto& kf : timeline.keyframes) {
        float kf_x = cursor.x + (float)kf.frame / timeline.total_frames * track_w;
        float kf_y = cursor.y + track_h * 0.5f;
        draw_list->AddQuadFilled(
            ImVec2(kf_x, kf_y - 6), ImVec2(kf_x + 6, kf_y),
            ImVec2(kf_x, kf_y + 6), ImVec2(kf_x - 6, kf_y),
            IM_COL32(255, 200, 50, 255));
    }

    // Clickable area to scrub
    ImGui::InvisibleButton("timeline_track", ImVec2(track_w, track_h));
    if (ImGui::IsItemActive()) {
        float mouse_x = ImGui::GetMousePos().x - cursor.x;
        timeline.current_frame = static_cast<int>(mouse_x / track_w * timeline.total_frames);
        timeline.current_frame = std::clamp(timeline.current_frame, 0, timeline.total_frames - 1);
    }

    // Keyframe list
    ImGui::Separator();
    for (size_t i = 0; i < timeline.keyframes.size(); i++) {
        auto& kf = timeline.keyframes[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("Frame %d:", kf.frame);
        ImGui::SameLine();
        ImGui::Text("Pose=%s", kf.pose_name.c_str());
        ImGui::SameLine();
        ImGui::Text("Mouth=%s", MouthShapeName(kf.mouth));
        ImGui::SameLine();
        if (ImGui::SmallButton("Go")) {
            timeline.current_frame = kf.frame;
        }
        ImGui::PopID();
    }

    ImGui::End();
}

void App::draw_pose_palette() {
    ImGui::Begin("Poses");

    ImGui::Text("Click or press shortcut key:");
    ImGui::Separator();

    for (size_t i = 0; i < character.poses.size(); i++) {
        auto& pose = character.poses[i];
        bool is_current = (character.current_pose == pose.name);

        if (is_current) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.7f, 0.3f, 1.0f));
        }

        char label[64];
        snprintf(label, sizeof(label), "%s [%c]", pose.name.c_str(),
            (char)('1' + i));

        if (ImGui::Button(label, ImVec2(-1, 35))) {
            apply_pose(pose.name);
        }

        if (is_current) {
            ImGui::PopStyleColor();
        }
    }

    ImGui::End();
}

void App::draw_mouth_palette() {
    ImGui::Begin("Mouth Shapes");

    ImGui::Text("Click or press shortcut key:");
    ImGui::Separator();

    const char* mouth_keys[] = {"Q", "W", "E", "R", "T", "Y", "U"};

    for (int i = 0; i < static_cast<int>(MouthShape::COUNT); i++) {
        MouthShape shape = static_cast<MouthShape>(i);
        bool is_current = (character.current_mouth == shape);

        if (is_current) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.7f, 0.3f, 1.0f));
        }

        char label[64];
        snprintf(label, sizeof(label), "%s [%s]", MouthShapeName(shape), mouth_keys[i]);

        if (ImGui::Button(label, ImVec2(-1, 30))) {
            apply_mouth(shape);
        }

        if (is_current) {
            ImGui::PopStyleColor();
        }
    }

    ImGui::End();
}

void App::draw_shortcuts_panel() {
    ImGui::Begin("Shortcuts", &show_shortcuts);

    ImGui::Text("Pose Shortcuts:");
    ImGui::BulletText("1-5: Select pose");
    ImGui::Separator();
    ImGui::Text("Mouth Shortcuts:");
    ImGui::BulletText("Q W E R T Y U: Select mouth shape");
    ImGui::Separator();
    ImGui::Text("Transport:");
    ImGui::BulletText("Space: Play/Pause");
    ImGui::BulletText("Enter: Stop (rewind)");
    ImGui::BulletText("Left/Right: Step frame");
    ImGui::BulletText("K: Add keyframe");
    ImGui::BulletText("Delete: Remove keyframe at cursor");
    ImGui::Separator();
    ImGui::BulletText("F1: Toggle this panel");

    ImGui::End();
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void App::play_pause() {
    timeline.playing = !timeline.playing;
}

void App::stop() {
    timeline.playing = false;
    timeline.current_frame = 0;
}

void App::step_forward() {
    timeline.playing = false;
    timeline.current_frame = std::min(timeline.current_frame + 1, timeline.total_frames - 1);
}

void App::step_backward() {
    timeline.playing = false;
    timeline.current_frame = std::max(timeline.current_frame - 1, 0);
}

void App::apply_pose(const std::string& pose_name) {
    character.current_pose = pose_name;
}

void App::apply_mouth(MouthShape shape) {
    character.current_mouth = shape;
}

void App::add_keyframe() {
    // Check if a keyframe already exists at this frame
    for (auto& kf : timeline.keyframes) {
        if (kf.frame == timeline.current_frame) {
            // Update existing keyframe
            kf.pose_name = character.current_pose;
            kf.mouth = character.current_mouth;
            return;
        }
    }

    Keyframe kf;
    kf.frame = timeline.current_frame;
    kf.pose_name = character.current_pose;
    kf.mouth = character.current_mouth;
    timeline.keyframes.push_back(kf);
    timeline.sort_keyframes();
}

void App::delete_keyframe_at_cursor() {
    auto it = std::remove_if(timeline.keyframes.begin(), timeline.keyframes.end(),
        [this](const Keyframe& kf) { return kf.frame == timeline.current_frame; });
    timeline.keyframes.erase(it, timeline.keyframes.end());
}

// ---------------------------------------------------------------------------
// Script Panel
// ---------------------------------------------------------------------------

bool App::is_script_mode() const {
    // Script mode when there's non-whitespace content in the script editor
    for (int i = 0; script_text[i] != '\0'; i++) {
        if (script_text[i] != ' ' && script_text[i] != '\n' &&
            script_text[i] != '\r' && script_text[i] != '\t')
            return true;
    }
    return false;
}

void App::compile_script() {
    script_errors.clear();

    std::string source(script_text);

    // Lexer
    ScriptLexer lexer;
    auto tokens = lexer.tokenize(source);

    // Parser
    ScriptParser parser;
    auto ast = parser.parse(tokens, script_errors);

    // If parse errors, don't compile
    bool has_parse_errors = false;
    for (auto& e : script_errors) {
        if (e.severity == ScriptSeverity::Error) { has_parse_errors = true; break; }
    }
    if (has_parse_errors) return;

    // Compiler
    ScriptCompiler compiler;
    std::vector<Keyframe> new_keyframes;
    ScriptResult result = compiler.compile(ast, character.poses, new_keyframes);

    // Merge compiler errors
    for (auto& e : result.errors) {
        script_errors.push_back(e);
    }

    // Check for hard errors before replacing timeline
    if (!result.has_errors()) {
        timeline.keyframes = new_keyframes;
        timeline.fps = result.fps;
        timeline.total_frames = result.total_frames;
        timeline.sort_keyframes();
    }

    script_dirty = false;
}

void App::draw_script_panel() {
    ImGui::Begin("Script");

    // Toolbar
    if (ImGui::Button("Compile")) {
        compile_script();
    }
    ImGui::SameLine();
    ImGui::Checkbox("Auto", &script_auto_compile);
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Auto-compile when script text changes");
    }

    ImGui::Separator();

    // Script text editor
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float editor_height = avail.y * 0.65f;
    if (editor_height < 100.0f) editor_height = 100.0f;

    if (ImGui::InputTextMultiline("##script_editor", script_text, sizeof(script_text),
            ImVec2(-1, editor_height), ImGuiInputTextFlags_AllowTabInput)) {
        script_dirty = true;
        if (script_auto_compile && is_script_mode()) {
            compile_script();
        }
    }

    ImGui::Separator();

    // Error / status display
    if (!is_script_mode()) {
        ImGui::TextColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Manual mode — type a script to enable script mode");
    } else if (script_errors.empty()) {
        ImGui::TextColored(ImVec4(0.3f, 0.9f, 0.3f, 1.0f), "OK — %zu keyframes generated",
            timeline.keyframes.size());
    } else {
        for (auto& err : script_errors) {
            ImVec4 col = (err.severity == ScriptSeverity::Error)
                ? ImVec4(1.0f, 0.3f, 0.3f, 1.0f)
                : ImVec4(1.0f, 0.9f, 0.3f, 1.0f);
            const char* prefix = (err.severity == ScriptSeverity::Error) ? "Error" : "Warning";
            ImGui::TextColored(col, "Line %d [%s]: %s", err.line, prefix, err.message.c_str());
        }
    }

    ImGui::End();
}
