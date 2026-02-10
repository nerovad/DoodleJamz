#include "script_lexer.h"
#include <cctype>
#include <sstream>

static bool starts_with(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool ScriptLexer::is_keyword(const std::string& word, TokenType& out_type) {
    if (word == "pose")  { out_type = TokenType::Pose;  return true; }
    if (word == "mouth") { out_type = TokenType::Mouth; return true; }
    if (word == "hold")  { out_type = TokenType::Hold;  return true; }
    if (word == "say")   { out_type = TokenType::Say;   return true; }
    if (word == "speed") { out_type = TokenType::Speed; return true; }
    if (word == "seq")   { out_type = TokenType::Seq;   return true; }
    if (word == "do")    { out_type = TokenType::Do;    return true; }
    return false;
}

Token ScriptLexer::make_token(TokenType type, const std::string& text, int line) {
    Token t;
    t.type = type;
    t.text = text;
    t.line = line;
    return t;
}

Token ScriptLexer::make_time_token(const std::string& text, int line, bool relative) {
    Token t;
    t.type = relative ? TokenType::RelTime : TokenType::AbsTime;
    t.text = text;
    t.line = line;

    // Parse the numeric part and unit
    std::string num_str;
    size_t i = 0;
    // Skip leading @ or +
    if (!text.empty() && (text[0] == '@' || text[0] == '+')) i = 1;

    while (i < text.size() && (std::isdigit(text[i]) || text[i] == '.')) {
        num_str += text[i++];
    }

    if (!num_str.empty()) {
        t.number = std::stod(num_str);
    }

    if (i < text.size()) {
        t.is_frames = (text[i] == 'f');
    }

    return t;
}

std::vector<Token> ScriptLexer::tokenize(const std::string& source) {
    std::vector<Token> tokens;
    std::istringstream stream(source);
    std::string line;
    int line_num = 0;

    while (std::getline(stream, line)) {
        line_num++;
        tokenize_line(line, line_num, tokens);
        tokens.push_back(make_token(TokenType::EndOfLine, "", line_num));
    }

    return tokens;
}

void ScriptLexer::tokenize_line(const std::string& line, int line_num, std::vector<Token>& out) {
    size_t i = 0;
    size_t len = line.size();

    while (i < len) {
        // Skip whitespace
        if (std::isspace(line[i])) { i++; continue; }

        // Comment
        if (line[i] == '#') return;

        // Braces
        if (line[i] == '{') {
            out.push_back(make_token(TokenType::LBrace, "{", line_num));
            i++; continue;
        }
        if (line[i] == '}') {
            out.push_back(make_token(TokenType::RBrace, "}", line_num));
            i++; continue;
        }

        // @ prefix — metadata or absolute time
        if (line[i] == '@') {
            size_t start = i;
            i++; // skip @
            // Read the rest of the token
            std::string word;
            while (i < len && !std::isspace(line[i]) && line[i] != '{' && line[i] != '}') {
                word += line[i++];
            }

            std::string full = "@" + word;

            if (word == "fps") {
                out.push_back(make_token(TokenType::Fps, full, line_num));
            } else if (word == "length") {
                out.push_back(make_token(TokenType::Length, full, line_num));
            } else {
                // Absolute time: @0s, @60f, etc.
                out.push_back(make_time_token(full, line_num, false));
            }
            continue;
        }

        // + prefix — relative time
        if (line[i] == '+') {
            size_t start = i;
            i++; // skip +
            std::string word;
            while (i < len && !std::isspace(line[i]) && line[i] != '{' && line[i] != '}') {
                word += line[i++];
            }
            out.push_back(make_time_token("+" + word, line_num, true));
            continue;
        }

        // String literal
        if (line[i] == '"') {
            i++; // skip opening quote
            std::string str;
            while (i < len && line[i] != '"') {
                if (line[i] == '\\' && i + 1 < len) {
                    str += line[++i];
                } else {
                    str += line[i];
                }
                i++;
            }
            if (i < len) i++; // skip closing quote
            Token t = make_token(TokenType::StringLit, str, line_num);
            out.push_back(t);
            continue;
        }

        // Number (standalone, e.g. after @fps)
        if (std::isdigit(line[i])) {
            std::string num_str;
            while (i < len && (std::isdigit(line[i]) || line[i] == '.')) {
                num_str += line[i++];
            }
            // Check for trailing unit (s or f)
            bool has_unit = false;
            bool is_frames = false;
            if (i < len && (line[i] == 's' || line[i] == 'f')) {
                has_unit = true;
                is_frames = (line[i] == 'f');
                num_str += line[i++];
            }
            Token t;
            t.type = TokenType::Number;
            t.text = num_str;
            t.line = line_num;
            t.number = std::stod(num_str.substr(0, num_str.size() - (has_unit ? 1 : 0)));
            t.is_frames = is_frames;
            out.push_back(t);
            continue;
        }

        // Identifier / keyword
        if (std::isalpha(line[i]) || line[i] == '_') {
            std::string word;
            while (i < len && (std::isalnum(line[i]) || line[i] == '_')) {
                word += line[i++];
            }
            TokenType kw_type;
            if (is_keyword(word, kw_type)) {
                out.push_back(make_token(kw_type, word, line_num));
            } else {
                out.push_back(make_token(TokenType::Identifier, word, line_num));
            }
            continue;
        }

        // Unknown character — skip
        i++;
    }
}
