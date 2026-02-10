#pragma once

#include "script_types.h"
#include <string>
#include <vector>

class ScriptLexer {
public:
    std::vector<Token> tokenize(const std::string& source);

private:
    void tokenize_line(const std::string& line, int line_num, std::vector<Token>& out);
    Token make_time_token(const std::string& text, int line, bool relative);
    Token make_token(TokenType type, const std::string& text, int line);

    static bool is_keyword(const std::string& word, TokenType& out_type);
};
