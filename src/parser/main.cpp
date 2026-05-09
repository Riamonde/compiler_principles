#include "../../include/Parser.hpp"
#include "../../include/Lexer.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <vector>
#include <string>
#include <algorithm>

namespace fs = std::filesystem;

// 打印使用说明
void printUsage(const char* program) {
    std::cout << "Usage:\n" << std::endl;
    std::cout << "  Single file mode:\n";
    std::cout << "    " << program << " <source_file> [options]\n" << std::endl;
    std::cout << "  Batch mode:\n";
    std::cout << "    " << program << " -b <test_dir> [options]\n" << std::endl;
    std::cout << "Options:\n";
    std::cout << "  -t, --table <path>    Path to SLR table CSV (default: data/table.csv)\n";
    std::cout << "  -g, --grammar <path>  Path to grammar file (default: data/grammar.txt)\n";
    std::cout << "  -o, --output <dir>    Output directory (default: output)\n";
    std::cout << "  -d, --debug           Enable debug mode\n";
    std::cout << "  -h, --help            Show this help message\n" << std::endl;
    std::cout << "Examples:\n";
    std::cout << "  " << program << " tests/test1.c--\n";
    std::cout << "  " << program << " -b tests/ -o output\n";
    std::cout << "  " << program << " tests/test1.c-- -d -t data/table.csv\n";
}

// 处理单个文件
bool processFile(const std::string& source_path, 
                 const std::string& table_path,
                 const std::string& grammar_path,
                 const std::string& output_dir,
                 bool debug_mode) {
    std::cout << "\n========================================" << std::endl;
    std::cout << "Processing: " << source_path << std::endl;
    std::cout << "========================================\n" << std::endl;
    
    Parser parser;
    parser.setDebugMode(debug_mode);
    
    // 1. 加载 SLR 分析表
    std::cout << "[1/4] Loading SLR table: " << table_path << std::endl;
    if (!parser.loadTable(table_path)) {
        std::cerr << "ERROR: " << parser.getErrorMessage() << std::endl;
        return false;
    }
    std::cout << "      OK\n" << std::endl;
    
    // 2. 加载文法
    std::cout << "[2/4] Loading grammar: " << grammar_path << std::endl;
    if (!parser.loadGrammar(grammar_path)) {
        std::cerr << "ERROR: " << parser.getErrorMessage() << std::endl;
        return false;
    }
    std::cout << "      OK\n" << std::endl;
    
    // 3. 读取源代码
    std::ifstream source_file(source_path);
    if (!source_file.is_open()) {
        std::cerr << "ERROR: Cannot open source file: " << source_path << std::endl;
        return false;
    }
    
    std::stringstream buffer;
    buffer << source_file.rdbuf();
    std::string source_code = buffer.str();
    source_file.close();
    
    std::cout << "[3/4] Loading source: " << source_path;
    std::cout << " (" << source_code.length() << " bytes)" << std::endl;
    std::cout << "      OK\n" << std::endl;
    
    // 4. 词法分析
    std::cout << "[4/4] Lexical analysis..." << std::endl;
    Lexer lexer;
    std::vector<Token> tokens = lexer.tokenize(source_code);
    std::cout << "      Generated " << tokens.size() << " tokens\n" << std::endl;
    
    // 5. 语法分析
    std::cout << "=== Starting Syntax Analysis ===\n" << std::endl;
    
    bool success = parser.parse(tokens);
    
    // 准备输出目录
    fs::create_directories(output_dir);
    std::string base_name = fs::path(source_path).stem().string();
    
    if (success) {
        // 输出规约序列到单独文件
        std::string reduction_file = output_dir + "/" + base_name + "_reductions.txt";
        std::ofstream reduction_out(reduction_file);
        if (reduction_out.is_open()) {
            parser.printReductionSequenceToFile(reduction_out);
            reduction_out.close();
            std::cout << "Reductions written to: " << reduction_file << std::endl;
        }
        
        // 输出 AST 到单独文件
        std::string ast_file = output_dir + "/" + base_name + "_ast.txt";
        std::ofstream ast_out(ast_file);
        if (ast_out.is_open()) {
            ast_out << "=== Abstract Syntax Tree ===\n";
            ast_out << "Source file: " << source_path << "\n\n";
            parser.printTreeToFile(ast_out);
            ast_out << "\n=== End of AST ===\n";
            ast_out.close();
            std::cout << "AST written to: " << ast_file << std::endl;
        }
        
        // 输出主文件
        std::string main_file = output_dir + "/" + base_name + ".txt";
        std::ofstream main_out(main_file);
        if (main_out.is_open()) {
            main_out << "=== C-- Compiler: Syntax Analysis Result ===\n\n";
            main_out << "Source file: " << source_path << "\n";
            main_out << "Table: " << table_path << "\n";
            main_out << "Grammar: " << grammar_path << "\n\n";
            main_out << "=== Token Stream ===\n";
            for (const auto& token : tokens) {
                main_out << token.toString() << "\n";
            }
            main_out << "\n=== Syntax Analysis Result ===\n";
            main_out << "SUCCESS: Syntax analysis completed!\n\n";
            main_out << "Reduction sequence: " << reduction_file << "\n";
            main_out << "AST: " << ast_file << "\n";
            main_out << "\n=== Compilation Complete ===\n";
            main_out.close();
            std::cout << "Main output written to: " << main_file << std::endl;
        }
        
        std::cout << "SUCCESS: Syntax analysis completed!\n" << std::endl;
        
    } else {
        // 输出错误信息
        std::string error_file = output_dir + "/" + base_name + "_error.txt";
        std::ofstream error_out(error_file);
        if (error_out.is_open()) {
            error_out << "=== Syntax Analysis Error ===\n";
            error_out << "Source file: " << source_path << "\n\n";
            error_out << "Error: " << parser.getErrorMessage() << "\n";
            error_out.close();
            std::cout << "Error written to: " << error_file << std::endl;
        }
        
        // 输出主文件
        std::string main_file = output_dir + "/" + base_name + ".txt";
        std::ofstream main_out(main_file);
        if (main_out.is_open()) {
            main_out << "=== C-- Compiler: Syntax Analysis Result ===\n\n";
            main_out << "Source file: " << source_path << "\n";
            main_out << "FAILED: " << parser.getErrorMessage() << "\n";
            main_out.close();
        }
        
        std::cout << "FAILED: " << parser.getErrorMessage() << std::endl;
    }
    
    return success;
}

// 批量处理目录中的所有测试文件
void processDirectory(const std::string& test_dir,
                      const std::string& table_path,
                      const std::string& grammar_path,
                      const std::string& output_dir,
                      bool debug_mode) {
    std::cout << "\n========================================" << std::endl;
    std::cout << "Batch Testing Mode" << std::endl;
    std::cout << "Test directory: " << test_dir << std::endl;
    std::cout << "Output directory: " << output_dir << std::endl;
    std::cout << "========================================\n" << std::endl;
    
    std::vector<std::string> test_files;
    
    // 收集所有测试文件
    try {
        for (const auto& entry : fs::directory_iterator(test_dir)) {
            if (entry.is_regular_file()) {
                std::string ext = entry.path().extension().string();
                if (ext == ".c--" || ext == ".c" || ext == ".cpp") {
                    test_files.push_back(entry.path().string());
                }
            }
        }
    } catch (const fs::filesystem_error& e) {
        std::cerr << "ERROR: Cannot access directory " << test_dir << ": " << e.what() << std::endl;
        return;
    }
    
    if (test_files.empty()) {
        std::cerr << "No test files found in " << test_dir << std::endl;
        return;
    }
    
    std::sort(test_files.begin(), test_files.end());
    
    // 处理每个文件
    int success_count = 0;
    int fail_count = 0;
    
    for (const auto& test_file : test_files) {
        if (processFile(test_file, table_path, grammar_path, output_dir, debug_mode)) {
            success_count++;
        } else {
            fail_count++;
        }
    }
    
    // 打印汇总
    std::cout << "\n========================================" << std::endl;
    std::cout << "Test Summary" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Total files: " << test_files.size() << std::endl;
    std::cout << "Successful: " << success_count << std::endl;
    std::cout << "Failed: " << fail_count << std::endl;
    std::cout << "========================================\n" << std::endl;
    
    // 写入汇总文件
    std::string summary_file = output_dir + "/summary.txt";
    std::ofstream summary(summary_file);
    if (summary.is_open()) {
        summary << "=== Test Summary ===\n\n";
        summary << "Total files: " << test_files.size() << "\n";
        summary << "Successful: " << success_count << "\n";
        summary << "Failed: " << fail_count << "\n\n";
        summary << "=== Test Files ===\n";
        for (const auto& f : test_files) {
            summary << f << "\n";
        }
        summary.close();
        std::cout << "Summary written to: " << summary_file << std::endl;
    }
}

int main(int argc, char* argv[]) {
    // 默认参数
    std::string table_path = "data/table.csv";
    std::string grammar_path = "data/grammar.txt";
    std::string source_path = "";
    std::string output_dir = "output";
    bool debug_mode = false;
    bool batch_mode = false;
    std::string test_dir = "";
    
    // 解析命令行参数
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "-b" || arg == "--batch") {
            batch_mode = true;
            if (i + 1 < argc) {
                test_dir = argv[++i];
            } else {
                std::cerr << "ERROR: -b requires a directory argument" << std::endl;
                return 1;
            }
        } else if (arg == "-t" || arg == "--table") {
            if (i + 1 < argc) {
                table_path = argv[++i];
            } else {
                std::cerr << "ERROR: -t requires a path argument" << std::endl;
                return 1;
            }
        } else if (arg == "-g" || arg == "--grammar") {
            if (i + 1 < argc) {
                grammar_path = argv[++i];
            } else {
                std::cerr << "ERROR: -g requires a path argument" << std::endl;
                return 1;
            }
        } else if (arg == "-o" || arg == "--output") {
            if (i + 1 < argc) {
                output_dir = argv[++i];
            } else {
                std::cerr << "ERROR: -o requires a directory argument" << std::endl;
                return 1;
            }
        } else if (arg == "-d" || arg == "--debug") {
            debug_mode = true;
        } else if (arg[0] != '-') {
            source_path = arg;
        } else {
            std::cerr << "ERROR: Unknown option: " << arg << std::endl;
            printUsage(argv[0]);
            return 1;
        }
    }
    
    std::cout << "=== C-- Compiler: Syntax Analyzer ===" << std::endl;
    std::cout << "Compiler Principles Course Project" << std::endl;
    std::cout << "====================================\n" << std::endl;
    
    if (batch_mode) {
        if (test_dir.empty()) {
            std::cerr << "ERROR: Batch mode requires a test directory" << std::endl;
            return 1;
        }
        processDirectory(test_dir, table_path, grammar_path, output_dir, debug_mode);
    } else {
        if (source_path.empty()) {
            std::cerr << "ERROR: No source file specified" << std::endl;
            printUsage(argv[0]);
            return 1;
        }
        
        bool success = processFile(source_path, table_path, grammar_path, output_dir, debug_mode);
        return success ? 0 : 1;
    }
    
    return 0;
}