#pragma once

#include "types.h"
#include "script_types.h"
#include <SDL.h>
#include <string>
#include <vector>

struct ImFont;

class App {
public:
    bool init(SDL_Window* window, SDL_Renderer* renderer);
    void shutdown();
    void handle_event(const SDL_Event& event);
    void update();
    void render();

    bool should_quit() const { return quit_requested; }

private:
    // UI panels
    void draw_viewport();
    void draw_timeline();
    void draw_pose_palette();
    void draw_mouth_palette();
    void draw_shortcuts_panel();
    void draw_script_panel();

    // Timeline controls
    void play_pause();
    void stop();
    void step_forward();
    void step_backward();
    void add_keyframe();
    void delete_keyframe_at_cursor();

    // Pose application
    void apply_pose(const std::string& pose_name);
    void apply_mouth(MouthShape shape);

    // Script
    void compile_script();
    bool is_script_mode() const;

    // State
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    Character character;
    Timeline timeline;
    bool quit_requested = false;
    bool show_shortcuts = false;

    // Viewport
    float viewport_zoom = 1.0f;
    float viewport_offset_x = 0.0f;
    float viewport_offset_y = 0.0f;

    // Script state
    char script_text[4096] = {};
    std::vector<ScriptError> script_errors;
    bool script_auto_compile = false;
    bool script_dirty = false;

    // Placeholder rendering (before real sprites)
    void draw_placeholder_character();
    SDL_Color pose_color = {100, 150, 255, 255};
};
