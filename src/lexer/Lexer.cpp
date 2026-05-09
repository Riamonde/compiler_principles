#include "Lexer.hpp"
#include <algorithm>
#include <cctype>

// 构造函数：初始化映射并构建最小 DFA
Lexer::Lexer() {
  init_maps();
  nfa_ = build_cminus_nfa();
  dfa_ = nfa_to_dfa(nfa_);
  min_dfa_ = minimize_dfa(dfa_);
}

// 初始化关键字/运算符/界符映射
void Lexer::init_maps() {
  kw_map_ = {{"int", 1},    {"void", 2}, {"return", 3}, {"const", 4},
             {"main", 5},   {"float", 6},{"if", 7},     {"else", 8}};

  op_map_ = {{"+", 6},   {"-", 7},   {"*", 8},   {"/", 9},   {"%", 10},
             {"=", 11},  {">", 12},  {"<", 13},  {"==", 14}, {"<=", 15},
             {">=", 16}, {"!=", 17}, {"&&", 18}, {"||", 19}};

  se_map_ = {{"(", 20}, {")", 21}, {"{", 22}, {"}", 23}, {";", 24}, {",", 25}};
}

// 跳过空白字符和注释
void Lexer::skip_spaces_and_comments(const std::string &source, size_t &i,
                                     int &line, int &col) const {
  while (i < source.size()) {
    char c = source[i];

    // 空白
    if (std::isspace(static_cast<unsigned char>(c))) {
      if (c == '\n') {
        ++line;
        col = 1;
      } else {
        ++col;
      }
      ++i;
      continue;
    }

    // 单行注释 //
    if (c == '/' && i + 1 < source.size() && source[i + 1] == '/') {
      i += 2;
      col += 2;
      while (i < source.size() && source[i] != '\n') {
        ++i;
        ++col;
      }
      continue;
    }

    // 多行注释 /* ... */
    if (c == '/' && i + 1 < source.size() && source[i + 1] == '*') {
      i += 2;
      col += 2;
      while (i + 1 < source.size()) {
        if (source[i] == '\n') {
          ++line;
          col = 1;
          ++i;
          continue;
        }
        if (source[i] == '*' && source[i + 1] == '/') {
          i += 2;
          col += 2;
          break;
        }
        ++i;
        ++col;
      }
      continue;
    }
    break;
  }
}

// 根据 base_type + lexeme 组装最终 Token
Token Lexer::build_token_from_lexeme(const std::string &base_type,
                                     const std::string &lexeme, int line,
                                     int col) const {
  Token tk{TokenType::ERROR, lexeme, "", line, col};

  if (base_type == "IDN") {
    std::string lower = lexeme;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    auto it_kw = kw_map_.find(lower);
    if (it_kw != kw_map_.end()) {
      tk.type = TokenType::KW;
      tk.attr = std::to_string(it_kw->second);
    } else {
      tk.type = TokenType::IDN;
      tk.attr = lexeme;
    }
    return tk;
  }

  if (base_type == "INT") {
    tk.type = TokenType::INT;
    tk.attr = lexeme;
    return tk;
  }

  if (base_type == "FLOAT") {
    tk.type = TokenType::FLOAT;
    tk.attr = lexeme;
    return tk;
  }

  if (base_type == "SYMBOL") {
    auto it_op = op_map_.find(lexeme);
    if (it_op != op_map_.end()) {
      tk.type = TokenType::OP;
      tk.attr = std::to_string(it_op->second);
      return tk;
    }
    auto it_se = se_map_.find(lexeme);
    if (it_se != se_map_.end()) {
      tk.type = TokenType::SE;
      tk.attr = std::to_string(it_se->second);
      return tk;
    }
  }

  return tk;
}

// 扫描一个 token
Token Lexer::scan_one_token(const std::string &source, size_t &i, int &line,
                            int &col) const {
  int start_line = line;
  int start_col = col;
  size_t start_i = i;

  int cur = 0;
  int last_accept_state = -1;
  size_t last_accept_pos = i;

  size_t j = i;
  while (j < source.size()) {
    CharClass cc = get_char_class(source[j]);
    char in_class = 'X';
    if (cc == CharClass::LETTER)
      in_class = 'L';
    else if (cc == CharClass::DIGIT)
      in_class = 'D';
    else if (cc == CharClass::DOT)
      in_class = '.';
    else if (cc == CharClass::SYMBOL)
      in_class = 'S';

    auto it = min_dfa_[cur].next.find(in_class);
    if (it == min_dfa_[cur].next.end()) {
      break;
    }

    cur = it->second;
    if (min_dfa_[cur].is_end) {
      last_accept_state = cur;
      last_accept_pos = j;
    }
    ++j;
  }

  if (last_accept_state == -1) {
    Token err{TokenType::ERROR, std::string(1, source[i]), "",
              start_line, start_col};
    ++i;
    ++col;
    return err;
  }

  std::string lexeme = source.substr(start_i, last_accept_pos - start_i + 1);
  std::string base_type = min_dfa_[last_accept_state].token_type;

  Token tk = build_token_from_lexeme(base_type, lexeme, start_line, start_col);

  // 二字符符号回退处理
  if (tk.type == TokenType::ERROR && lexeme.size() > 1) {
    std::string one = lexeme.substr(0, 1);
    Token first = build_token_from_lexeme("SYMBOL", one, start_line, start_col);
    if (first.type != TokenType::ERROR) {
      tk = first;
      last_accept_pos = start_i;
    }
  }

  // 更新位置信息
  for (size_t p = start_i; p <= last_accept_pos && p < source.size(); ++p) {
    if (source[p] == '\n') {
      ++line;
      col = 1;
    } else {
      ++col;
    }
  }
  i = last_accept_pos + 1;

  return tk;
}

// 执行词法分析，返回 token 序列
std::vector<Token> Lexer::tokenize(const std::string &source_code) {
  std::vector<Token> tokens;
  symbol_map_.clear();

  size_t i = 0;
  int line = 1;
  int col = 1;

  while (i < source_code.size()) {
    skip_spaces_and_comments(source_code, i, line, col);
    if (i >= source_code.size()) {
      break;
    }

    Token tk = scan_one_token(source_code, i, line, col);
    tokens.push_back(tk);
    record_symbol_if_needed(tk);
  }

  Token eof{TokenType::END_OF_FILE, "EOF", "EOF", line, col};
  tokens.push_back(eof);
  return tokens;
}

// 若是首次出现的标识符则记录到符号表
void Lexer::record_symbol_if_needed(const Token &tk) {
  if (tk.type != TokenType::IDN) {
    return;
  }
  if (!symbol_map_.count(tk.lexeme)) {
    symbol_map_[tk.lexeme] = SymbolEntry{tk.lexeme, "IDN", tk.line, tk.col};
  }
}

// 获取符号表
std::vector<SymbolEntry> Lexer::get_symbol_table() const {
  std::vector<SymbolEntry> out;
  out.reserve(symbol_map_.size());
  for (const auto &kv : symbol_map_) {
    out.push_back(kv.second);
  }
  std::sort(out.begin(), out.end(), [](const SymbolEntry &a, const SymbolEntry &b) {
    if (a.line != b.line)
      return a.line < b.line;
    return a.col < b.col;
  });
  return out;
}
