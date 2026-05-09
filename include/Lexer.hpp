#pragma once

#include "Token.hpp"
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

// 1. 自动机边结构
struct Edge {
  char label;
  int to;
};

// 2. NFA 状态结构
struct NFAState {
  int id = 0;
  std::vector<Edge> edges;
  bool is_end = false;
  std::string token_type;
};

// 3. DFA 状态结构
struct DFAState {
  int id = 0;
  std::set<int> nfa_indices;
  std::map<char, int> next;
  bool is_end = false;
  std::string token_type;
};

// 4. 符号表项
struct SymbolEntry {
  std::string name;
  std::string type; 
  int line;
  int col;
};

// 5. C-- 词法分析器
class Lexer {
public:
  Lexer();
  std::vector<Token> tokenize(const std::string &source_code);
  std::vector<SymbolEntry> get_symbol_table() const;

private:
  enum class CharClass { LETTER, DIGIT, DOT, SYMBOL, OTHER };

  static constexpr char EPSILON = '~';

  std::unordered_map<std::string, int> kw_map_;
  std::unordered_map<std::string, int> op_map_;
  std::unordered_map<std::string, int> se_map_;
  std::unordered_map<std::string, SymbolEntry> symbol_map_;

  std::vector<NFAState> nfa_;
  std::vector<DFAState> dfa_;
  std::vector<DFAState> min_dfa_;

  void init_maps();

  std::vector<NFAState> build_cminus_nfa() const;

  std::set<int> epsilon_closure(const std::set<int> &states,
                                const std::vector<NFAState> &nfa) const;

  std::set<int> move(const std::set<int> &states, char a,
                     const std::vector<NFAState> &nfa) const;

  std::vector<DFAState> nfa_to_dfa(const std::vector<NFAState> &nfa) const;

  std::vector<DFAState> minimize_dfa(const std::vector<DFAState> &dfa) const;

  CharClass get_char_class(char c) const;

  void skip_spaces_and_comments(const std::string &source, size_t &i, int &line,
                                int &col) const;

  Token scan_one_token(const std::string &source, size_t &i, int &line,
                       int &col) const;

  Token build_token_from_lexeme(const std::string &base_type,
                                const std::string &lexeme, int line,
                                int col) const;

  void record_symbol_if_needed(const Token &tk);
};
