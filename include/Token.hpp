#pragma once

#include <string>

// 词法单元种别
enum class TokenType {
  KW,
  OP,
  SE,
  IDN,
  INT,
  FLOAT,
  END_OF_FILE,
  ERROR
};

// 前置声明，供 Token 成员函数调用
inline std::string token_type_to_string(TokenType type);

// Token 数据结构
struct Token {
  TokenType type;
  std::string lexeme;
  std::string attr;
  int line;
  int col;

  std::string toString() const {
    if (type == TokenType::ERROR) {
      return lexeme + "\t<ERROR," + std::to_string(line) + "," +
             std::to_string(col) + ">";
    }
    if (type == TokenType::END_OF_FILE) {
      return "EOF\t<EOF,EOF>";
    }
    return lexeme + "\t<" + token_type_to_string(type) + "," + attr + ">";
  }

  std::string to_output_format() const {
    return toString();
  }
};

// 将 TokenType 转换为输出字符串
inline std::string token_type_to_string(TokenType type) {
  switch (type) {
  case TokenType::KW:
    return "KW";
  case TokenType::OP:
    return "OP";
  case TokenType::SE:
    return "SE";
  case TokenType::IDN:
    return "IDN";
  case TokenType::INT:
    return "INT";
  case TokenType::FLOAT:
    return "FLOAT";
  case TokenType::END_OF_FILE:
    return "EOF";
  case TokenType::ERROR:
    return "ERROR";
  default:
    return "ERROR";
  }
}

// 将 Token 格式化
inline std::string token_to_output_line(const Token &tk) {
  if (tk.type == TokenType::ERROR) {
    return tk.lexeme + "\t<ERROR," + std::to_string(tk.line) + "," +
           std::to_string(tk.col) + ">";
  }
  if (tk.type == TokenType::END_OF_FILE) {
    return "EOF\t<EOF,EOF>";
  }
  return tk.lexeme + "\t<" + token_type_to_string(tk.type) + "," + tk.attr +
         ">";
}
