#include "script_parser.h"

Token ScriptParser::eof_token = {TokenType::EndOfLine, "", 0.0, false, 0};

const Token& ScriptParser::peek() const {
    if (pos_ < tokens_->size()) return (*tokens_)[pos_];
    return eof_token;
}

const Token& ScriptParser::advance() {
    if (pos_ < tokens_->size()) return (*tokens_)[pos_++];
    return eof_token;
}

bool ScriptParser::at_end() const {
    return pos_ >= tokens_->size();
}

bool ScriptParser::match(TokenType type) {
    if (!at_end() && peek().type == type) {
        advance();
        return true;
    }
    return false;
}

void ScriptParser::skip_to_eol() {
    while (!at_end() && peek().type != TokenType::EndOfLine)
        advance();
    if (!at_end()) advance(); // consume EOL
}

void ScriptParser::error(int line, const std::string& msg) {
    errors_->push_back({line, ScriptSeverity::Error, msg});
}

void ScriptParser::warning(int line, const std::string& msg) {
    errors_->push_back({line, ScriptSeverity::Warning, msg});
}

std::vector<ASTNode> ScriptParser::parse(const std::vector<Token>& tokens, std::vector<ScriptError>& errors) {
    tokens_ = &tokens;
    errors_ = &errors;
    pos_ = 0;

    std::vector<ASTNode> nodes;

    while (!at_end()) {
        if (peek().type == TokenType::EndOfLine) {
            advance();
            continue;
        }
        parse_line(nodes);
    }

    return nodes;
}

void ScriptParser::parse_line(std::vector<ASTNode>& out) {
    const Token& tok = peek();

    switch (tok.type) {
        case TokenType::Fps:
            out.push_back(parse_fps());
            break;
        case TokenType::Length:
            out.push_back(parse_length());
            break;
        case TokenType::AbsTime:
            out.push_back(parse_abs_time());
            break;
        case TokenType::RelTime:
            out.push_back(parse_rel_time());
            break;
        case TokenType::Hold:
            out.push_back(parse_hold());
            break;
        case TokenType::Say:
            out.push_back(parse_say());
            break;
        case TokenType::Seq:
            out.push_back(parse_seq_def());
            break;
        case TokenType::Do:
            out.push_back(parse_do());
            break;
        case TokenType::Pose:
        case TokenType::Mouth:
            parse_pose_mouth(out);
            break;
        default:
            error(tok.line, "Unexpected token: '" + tok.text + "'");
            skip_to_eol();
            break;
    }
}

ASTNode ScriptParser::parse_fps() {
    const Token& tok = advance(); // consume @fps
    ASTNode node;
    node.type = NodeType::Fps;
    node.line = tok.line;

    if (!at_end() && peek().type == TokenType::Number) {
        const Token& num = advance();
        node.time_value = num.number;
    } else {
        error(tok.line, "@fps requires a number (e.g. @fps 24)");
    }

    skip_to_eol();
    return node;
}

ASTNode ScriptParser::parse_length() {
    const Token& tok = advance(); // consume @length
    ASTNode node;
    node.type = NodeType::Length;
    node.line = tok.line;

    if (!at_end() && peek().type == TokenType::Number) {
        const Token& num = advance();
        node.time_value = num.number;
        node.is_frames = num.is_frames;
    } else {
        error(tok.line, "@length requires a time value (e.g. @length 10s)");
    }

    skip_to_eol();
    return node;
}

ASTNode ScriptParser::parse_abs_time() {
    const Token& tok = advance();
    ASTNode node;
    node.type = NodeType::AbsTime;
    node.line = tok.line;
    node.time_value = tok.number;
    node.is_frames = tok.is_frames;
    skip_to_eol();
    return node;
}

ASTNode ScriptParser::parse_rel_time() {
    const Token& tok = advance();
    ASTNode node;
    node.type = NodeType::RelTime;
    node.line = tok.line;
    node.time_value = tok.number;
    node.is_frames = tok.is_frames;
    skip_to_eol();
    return node;
}

ASTNode ScriptParser::parse_hold() {
    const Token& tok = advance(); // consume 'hold'
    ASTNode node;
    node.type = NodeType::Hold;
    node.line = tok.line;

    if (!at_end() && peek().type == TokenType::Number) {
        const Token& num = advance();
        node.time_value = num.number;
        node.is_frames = num.is_frames;
    } else {
        error(tok.line, "hold requires a time value (e.g. hold 1s)");
    }

    skip_to_eol();
    return node;
}

ASTNode ScriptParser::parse_say() {
    const Token& tok = advance(); // consume 'say'
    ASTNode node;
    node.type = NodeType::Say;
    node.line = tok.line;

    if (!at_end() && peek().type == TokenType::StringLit) {
        node.text = advance().text;
    } else {
        error(tok.line, "say requires a quoted string (e.g. say \"Hello!\")");
        skip_to_eol();
        return node;
    }

    // Optional: speed parameter
    if (!at_end() && peek().type == TokenType::Speed) {
        advance(); // consume 'speed'
        if (!at_end() && peek().type == TokenType::Number) {
            node.speed = advance().number;
        } else {
            error(tok.line, "speed requires a number (e.g. speed 0.8)");
        }
    }

    skip_to_eol();
    return node;
}

ASTNode ScriptParser::parse_seq_def() {
    const Token& tok = advance(); // consume 'seq'
    ASTNode node;
    node.type = NodeType::SeqDef;
    node.line = tok.line;

    // Sequence name
    if (!at_end() && peek().type == TokenType::Identifier) {
        node.name = advance().text;
    } else {
        error(tok.line, "seq requires a name (e.g. seq wave_greeting { ... })");
        skip_to_eol();
        return node;
    }

    // Opening brace (may be on same line or next)
    // Skip EOLs to find the brace
    while (!at_end() && peek().type == TokenType::EndOfLine) advance();

    if (!match(TokenType::LBrace)) {
        error(tok.line, "seq body requires opening '{'");
        return node;
    }

    // Skip EOL after brace
    while (!at_end() && peek().type == TokenType::EndOfLine) advance();

    // Parse body until closing brace
    while (!at_end() && peek().type != TokenType::RBrace) {
        if (peek().type == TokenType::EndOfLine) {
            advance();
            continue;
        }
        parse_line(node.children);
    }

    if (!match(TokenType::RBrace)) {
        error(tok.line, "seq body requires closing '}'");
    }

    skip_to_eol();
    return node;
}

ASTNode ScriptParser::parse_do() {
    const Token& tok = advance(); // consume 'do'
    ASTNode node;
    node.type = NodeType::SeqInvoke;
    node.line = tok.line;

    if (!at_end() && peek().type == TokenType::Identifier) {
        node.name = advance().text;
    } else {
        error(tok.line, "do requires a sequence name (e.g. do wave_greeting)");
    }

    skip_to_eol();
    return node;
}

void ScriptParser::parse_pose_mouth(std::vector<ASTNode>& out) {
    // Can have "pose Name", "mouth Shape", or "pose Name mouth Shape" on one line
    int line = peek().line;

    while (!at_end() && peek().type != TokenType::EndOfLine) {
        if (peek().type == TokenType::Pose) {
            advance(); // consume 'pose'
            ASTNode node;
            node.type = NodeType::Pose;
            node.line = line;
            if (!at_end() && peek().type == TokenType::Identifier) {
                node.name = advance().text;
            } else {
                error(line, "pose requires a name (e.g. pose Idle)");
                skip_to_eol();
                return;
            }
            out.push_back(node);
        } else if (peek().type == TokenType::Mouth) {
            advance(); // consume 'mouth'
            ASTNode node;
            node.type = NodeType::Mouth;
            node.line = line;
            if (!at_end() && peek().type == TokenType::Identifier) {
                node.name = advance().text;
            } else {
                error(line, "mouth requires a shape name (e.g. mouth Closed)");
                skip_to_eol();
                return;
            }
            out.push_back(node);
        } else {
            error(line, "Expected 'pose' or 'mouth', got '" + peek().text + "'");
            skip_to_eol();
            return;
        }
    }

    if (!at_end()) advance(); // consume EOL
}
