#pragma once

#include <string>
#include <vector>

// ---- Tokens ----

enum class TokenType {
    // Metadata
    Fps,        // @fps
    Length,     // @length
    // Time
    AbsTime,    // @0s or @60f
    RelTime,    // +0.5s or +12f
    // Commands
    Pose,       // pose
    Mouth,      // mouth
    Hold,       // hold
    Say,        // say
    Speed,      // speed (parameter after say)
    Seq,        // seq
    Do,         // do
    // Literals
    Identifier, // bare word (pose name, mouth name, seq name)
    StringLit,  // "quoted string"
    Number,     // numeric value (already parsed)
    LBrace,     // {
    RBrace,     // }
    // Special
    EndOfLine,
    Error
};

struct Token {
    TokenType type = TokenType::Error;
    std::string text;
    double number = 0.0;
    bool is_frames = false;  // true if unit is 'f', false if 's'
    int line = 0;
};

// ---- AST Nodes ----

enum class NodeType {
    Fps,
    Length,
    AbsTime,
    RelTime,
    Pose,
    Mouth,
    Hold,
    Say,
    SeqDef,
    SeqInvoke
};

struct ASTNode {
    NodeType type;
    int line = 0;

    // Fps / Length / AbsTime / RelTime / Hold
    double time_value = 0.0;
    bool is_frames = false;

    // Pose / Mouth / SeqDef name / SeqInvoke name
    std::string name;

    // Say
    std::string text;
    double speed = 1.0;

    // SeqDef body
    std::vector<ASTNode> children;
};

// ---- Script errors ----

enum class ScriptSeverity { Error, Warning };

struct ScriptError {
    int line = 0;
    ScriptSeverity severity = ScriptSeverity::Error;
    std::string message;
};

// ---- Compiled result ----

struct ScriptResult {
    int fps = 24;
    int total_frames = 240;
    std::vector<ScriptError> errors;
    bool has_errors() const {
        for (auto& e : errors)
            if (e.severity == ScriptSeverity::Error) return true;
        return false;
    }
};
