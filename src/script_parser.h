#pragma once

#include "script_types.h"
#include <string>
#include <vector>

class ScriptParser {
public:
    std::vector<ASTNode> parse(const std::vector<Token>& tokens, std::vector<ScriptError>& errors);

private:
    const std::vector<Token>* tokens_ = nullptr;
    std::vector<ScriptError>* errors_ = nullptr;
    size_t pos_ = 0;

    const Token& peek() const;
    const Token& advance();
    bool at_end() const;
    bool match(TokenType type);
    void skip_to_eol();
    void error(int line, const std::string& msg);
    void warning(int line, const std::string& msg);

    void parse_line(std::vector<ASTNode>& out);
    ASTNode parse_fps();
    ASTNode parse_length();
    ASTNode parse_abs_time();
    ASTNode parse_rel_time();
    ASTNode parse_hold();
    ASTNode parse_say();
    ASTNode parse_seq_def();
    ASTNode parse_do();
    void parse_pose_mouth(std::vector<ASTNode>& out);

    static Token eof_token;
};
