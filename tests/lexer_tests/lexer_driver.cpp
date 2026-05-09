#include "include/Lexer.hpp"
#include <fstream>
#include <iostream>
#include <iterator>

int main(int argc, char** argv) {
  if (argc < 2) return 1;
  std::ifstream in(argv[1], std::ios::binary);
  std::string src((std::istreambuf_iterator<char>(in)),
                  std::istreambuf_iterator<char>());

  Lexer lexer;
  auto tokens = lexer.tokenize(src);
  for (const auto& tk : tokens) {
    if (tk.type == TokenType::END_OF_FILE) {
      continue;
    }
    std::cout << tk.toString() << "\n";
  }

  // 导出符号表
  const char* symbol_out =
      (argc >= 3) ? argv[2] : ".\\tests\\lexer_tests\\symbol_table.txt";
  std::ofstream symfs(symbol_out, std::ios::binary);
  if (!symfs) {
    std::cerr << "failed to open symbol table output: " << symbol_out << "\n";
    return 2;
  }

  auto symbols = lexer.get_symbol_table();
  symfs << "name\ttype\tline\tcol\n";
  for (const auto& s : symbols) {
    symfs << s.name << "\t" << s.type << "\t" << s.line << "\t" << s.col
          << "\n";
  }

  std::cerr << "symbol table written to: " << symbol_out << "\n";
  return 0;
}