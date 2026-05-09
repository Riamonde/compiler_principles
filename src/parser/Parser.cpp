#include "../../include/Parser.hpp"
#include "../../include/ASTNodes.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>

Parser::Parser() = default;
Parser::~Parser() = default;

bool Parser::loadTable(const std::string& table_path) {
    return loadTableFromCSV(table_path);
}

namespace {
    static std::vector<std::string> splitCSVLine(const std::string& line) {
        std::vector<std::string> cells;
        std::string cell;
        bool in_quotes = false;

        for (size_t i = 0; i < line.size(); ++i) {
            char c = line[i];
            if (in_quotes) {
                if (c == '"') {
                    // 双引号转义
                    if (i + 1 < line.size() && line[i + 1] == '"') {
                        cell.push_back('"');
                        ++i;
                    } else {
                        in_quotes = false;
                    }
                } else {
                    cell.push_back(c);
                }
            } else {
                if (c == '"') {
                    in_quotes = true;
                } else if (c == ',') {
                    // 去掉 CR
                    if (!cell.empty() && cell.back() == '\r') cell.pop_back();
                    cells.push_back(cell);
                    cell.clear();
                } else {
                    cell.push_back(c);
                }
            }
        }

        if (!cell.empty() && cell.back() == '\r') cell.pop_back();
        cells.push_back(cell);
        return cells;
    }

    static inline void rtrimCR(std::string& s) {
        if (!s.empty() && s.back() == '\r') s.pop_back();
    }
}

bool Parser::loadTableFromCSV(const std::string& csv_path) {
    std::ifstream file(csv_path);
    if (!file.is_open()) {
        error_message_ = "Cannot open table file: " + csv_path;
        return false;
    }

    std::string line;
    if (!std::getline(file, line)) {
        error_message_ = "Empty CSV file";
        return false;
    }
    rtrimCR(line);

    std::vector<std::string> headers = splitCSVLine(line);

    for (size_t i = 0; i < headers.size(); ++i) {
        std::cerr << "[Header] " << i << ": '" << headers[i] << "'\n";
    }

    if (headers.size() < 2 || headers[0] != "state") {
        error_message_ = "Invalid CSV header";
        return false;
    }

    // 非终结符区起点：找到 "Program"
    size_t nt_begin = headers.size();
    for (size_t i = 1; i < headers.size(); ++i) {
        if (headers[i] == "Program") { nt_begin = i; break; }
    }
    if (nt_begin == headers.size()) {
        error_message_ = "Cannot find non-terminal start column 'Program' in table header";
        return false;
    }

    terminals_.assign(headers.begin() + 1, headers.begin() + nt_begin);
    non_terminals_.assign(headers.begin() + nt_begin, headers.end());

    action_table_.clear();
    goto_table_.clear();

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        rtrimCR(line);

        std::vector<std::string> cells = splitCSVLine(line);
        if (cells.size() < headers.size()) cells.resize(headers.size(), "");
        if (cells[0].empty()) continue;

        int state = std::stoi(cells[0]);

        // action
        for (size_t col = 1; col < nt_begin; ++col) {
            const std::string& value = cells[col];
            if (value.empty()) continue;

            ActionEntry entry('e', -1);
            if (value == "acc") entry = ActionEntry('a', 0);
            else if (value[0] == 's') entry = ActionEntry('s', std::stoi(value.substr(1)));
            else if (value[0] == 'r') entry = ActionEntry('r', std::stoi(value.substr(1)));
            else continue;

            action_table_[state][headers[col]] = entry;
        }

        // goto
        for (size_t col = nt_begin; col < headers.size(); ++col) {
            const std::string& value = cells[col];
            if (value.empty()) continue;
            goto_table_[state][headers[col]] = std::stoi(value);
        }
    }

    auto a = getAction(23, ")");
    std::cerr << "[TableDebug] Action[23][)] = "
              << (a.isShift() ? ("s" + std::to_string(a.value)) :
                  a.isReduce() ? ("r" + std::to_string(a.value)) :
                  a.isAccept() ? "acc" : "ERROR")
              << std::endl;

    return true;
}

bool Parser::loadGrammar(const std::string& grammar_path) {
    std::ifstream file(grammar_path);
    if (!file.is_open()) {
        error_message_ = "Cannot open grammar file: " + grammar_path;
        return false;
    }

    productions_.clear();

    auto trim = [](std::string s) {
        auto is_ws = [](unsigned char c) { return std::isspace(c) != 0; };
        while (!s.empty() && is_ws((unsigned char)s.front())) s.erase(s.begin());
        while (!s.empty() && is_ws((unsigned char)s.back())) s.pop_back();
        return s;
    };

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        line = trim(line);
        if (line.empty()) continue;
        if (line.rfind("#", 0) == 0 || line.rfind("//", 0) == 0) continue;

        size_t arrow_pos = line.find("->");
        if (arrow_pos == std::string::npos) continue;

        std::string lhs = trim(line.substr(0, arrow_pos));
        std::string rhs = trim(line.substr(arrow_pos + 2));

        Production prod;
        prod.lhs = lhs;

        std::istringstream iss(rhs);
        std::string symbol;
        while (iss >> symbol) {
            prod.rhs.push_back(symbol);
        }

        // 关键：把 “-> $” 当作 epsilon，内部存成空 RHS
        if (prod.rhs.size() == 1 && prod.rhs[0] == "$") {
            prod.rhs.clear();
        }

        productions_.push_back(std::move(prod));
    }

    // 与 SLRTableBuilder 对齐：插入增广产生式 Program' -> Program
    // 这会让 reduce 编号与 table.csv 中的 r编号一致
    if (!productions_.empty() && productions_.front().lhs == "Program") {
        Production aug;
        aug.lhs = "Program'";
        aug.rhs = {"Program"};
        productions_.insert(productions_.begin(), std::move(aug));
    }

    return !productions_.empty();
}

Parser::ActionEntry Parser::getAction(int state, const std::string& terminal) const {
    auto state_it = action_table_.find(state);
    if (state_it == action_table_.end()) return ActionEntry('e', -1);
    
    auto term_it = state_it->second.find(terminal);
    if (term_it == state_it->second.end()) return ActionEntry('e', -1);
    
    return term_it->second;
}

int Parser::getGoto(int state, const std::string& nonterminal) const {
    auto state_it = goto_table_.find(state);
    if (state_it == goto_table_.end()) return -1;
    
    auto nt_it = state_it->second.find(nonterminal);
    if (nt_it == state_it->second.end()) return -1;
    
    return nt_it->second;
}

std::string Parser::tokenToTerminal(const Token& token) const {
    switch (token.type) {
        case TokenType::KW: {
            // 只有特定的关键字才是终结符，其他可能是标识符
            std::string lower = token.lexeme;
            std::transform(lower.begin(), lower.end(), lower.begin(),
                [](unsigned char c) { return std::tolower(c); });
            
            // 检查是否是真正的关键字终结符
            static const std::vector<std::string> keywords = {
                "const", "else", "float", "if", "int", "return", "void"
            };
            
            for (const auto& kw : keywords) {
                if (lower == kw) return lower;
            }
            
            // 不是关键字，作为标识符处理
            return "Ident";
        }
        case TokenType::IDN: return "Ident";
        case TokenType::INT: return "IntConst";
        case TokenType::FLOAT: return "floatConst";
        case TokenType::OP:
        case TokenType::SE:
            // 运算符和界符直接返回 lexeme
            // 兼容：若词法器用 "EOF" 作为字符串，也当作 EOF 终结符
            if (token.lexeme == "EOF") return "EOF";
            return token.lexeme;
        case TokenType::END_OF_FILE:
            return "EOF";
        default:
            return token.lexeme;
    }
}

std::string Parser::tokenToLexemeForTrace(const Token& token) const {
    if (token.type == TokenType::END_OF_FILE) return "EOF";
    if (token.lexeme.empty() && tokenToTerminal(token) == "EOF") return "EOF";
    return token.lexeme;
}

ASTNodePtr Parser::doReduce(int prod_id, const std::vector<ASTNodePtr>& rhs_nodes) {
    const auto& prod = productions_[prod_id];
    
    // 根据 LHS 确定 NodeType
    NodeType node_type = NodeType::Ident;
    if (prod.lhs == "Program") node_type = NodeType::Program;
    else if (prod.lhs == "compUnit") node_type = NodeType::CompUnit;
    else if (prod.lhs == "topItem") node_type = NodeType::TopItem;
    else if (prod.lhs == "decl") node_type = NodeType::Decl;
    else if (prod.lhs == "constDecl") node_type = NodeType::ConstDecl;
    else if (prod.lhs == "varDecl") node_type = NodeType::VarDecl;
    else if (prod.lhs == "constDef") node_type = NodeType::ConstDef;
    else if (prod.lhs == "varDef") node_type = NodeType::VarDef;
    else if (prod.lhs == "funcDef") node_type = NodeType::FuncDef;
    else if (prod.lhs == "block") node_type = NodeType::Block;
    else if (prod.lhs == "blockItemList") node_type = NodeType::BlockItemList;
    else if (prod.lhs == "blockItem") node_type = NodeType::BlockItem;
    else if (prod.lhs == "stmt") node_type = NodeType::Stmt;
    else if (prod.lhs == "exp") node_type = NodeType::Exp;
    else if (prod.lhs == "cond") node_type = NodeType::Cond;
    else if (prod.lhs == "lVal") node_type = NodeType::LVal;
    else if (prod.lhs == "primaryExp") node_type = NodeType::PrimaryExp;
    else if (prod.lhs == "number") node_type = NodeType::Number;
    else if (prod.lhs == "unaryExp") node_type = NodeType::UnaryExp;
    else if (prod.lhs == "mulExp") node_type = NodeType::MulExp;
    else if (prod.lhs == "addExp") node_type = NodeType::AddExp;
    else if (prod.lhs == "relExp") node_type = NodeType::RelExp;
    else if (prod.lhs == "eqExp") node_type = NodeType::EqExp;
    else if (prod.lhs == "lAndExp") node_type = NodeType::LAndExp;
    else if (prod.lhs == "lOrExp") node_type = NodeType::LOrExp;
    else if (prod.lhs == "bType") node_type = NodeType::BType;
    else if (prod.lhs == "Ident") node_type = NodeType::Ident;
    else if (prod.lhs == "IntConst") node_type = NodeType::IntConst;
    else if (prod.lhs == "floatConst") node_type = NodeType::FloatConst;
    
    ASTNodePtr node = std::make_shared<ASTNode>(node_type, prod.lhs, prod_id);
    for (const auto& child : rhs_nodes) {
        node->children.push_back(child);
    }
    return node;
}

void Parser::printReductionSequence() const {
    std::cout << "Reduction sequence:" << std::endl;
    for (const auto& seq : reduction_sequence_) {
        std::cout << "  " << seq << std::endl;
    }
}

void Parser::printTree() const {
    if (ast_root_) {
        ::printTree(ast_root_);
    }
}

bool Parser::parse(const std::vector<Token>& tokens) {
    std::stack<int> state_stack;
    std::stack<ASTNodePtr> symbol_stack;
    
    state_stack.push(0);

    reduction_sequence_.clear();
    reduction_records_.clear();
    applied_reduction_rules_.clear();
    
    size_t token_idx = 0;
    
    while (true) {
        int current_state = state_stack.top();
        
        Token current_token = (token_idx < tokens.size()) ? tokens[token_idx] : tokens.back();
        std::string terminal = tokenToTerminal(current_token);
        
        if (debug_mode_) {
            std::cout << "Token[" << token_idx << "]: lexeme='" << current_token.lexeme
                      << "' -> terminal='" << terminal << "'" << std::endl;
            std::cout << "  Current state: " << current_state << std::endl;
        }

        ActionEntry action = getAction(current_state, terminal);

        if (debug_mode_) {
            std::cout << "  Action[" << current_state << "][" << terminal << "]: ";
            if (action.isShift()) std::cout << "s" << action.value;
            else if (action.isReduce()) std::cout << "r" << action.value;
            else if (action.isAccept()) std::cout << "acc";
            else std::cout << "ERROR";
            std::cout << std::endl << std::endl;
        }
        
        if (action.isError()) {
            ReductionRecord record;
            record.stack_top = terminal;
            record.current_input = tokenToLexemeForTrace(current_token);
            record.action = "error";
            reduction_records_.push_back(std::move(record));
            
            error_message_ = "Syntax error at line " + std::to_string(current_token.line) + 
                            ", col " + std::to_string(current_token.col) + ": '" + current_token.lexeme + "'";
            return false;
        }
        
        if (action.isShift()) {
            state_stack.push(action.value);
            // 根据 token 类型确定 NodeType
            NodeType node_type = NodeType::Ident;
            if (current_token.type == TokenType::KW) {
                node_type = NodeType::Ident;  // 关键字作为标识符
            } else if (current_token.type == TokenType::INT) {
                node_type = NodeType::IntConst;
            } else if (current_token.type == TokenType::FLOAT) {
                node_type = NodeType::FloatConst;
            } else if (current_token.type == TokenType::OP || current_token.type == TokenType::SE) {
                node_type = NodeType::Operator;
            }
            ASTNodePtr node = std::make_shared<ASTNode>(node_type, current_token.lexeme);
            symbol_stack.push(node);
            
            token_idx++;
        } else if (action.isReduce()) {
            int rule_num = action.value;
            if (rule_num >= productions_.size()) {
                error_message_ = "Invalid rule number: " + std::to_string(rule_num);
                return false;
            }
            
            const auto& prod = productions_[rule_num];

            applied_reduction_rules_.push_back(rule_num);
            
            // EPS 规约：不弹栈
            size_t pop_count = prod.rhs.size();
            // if (pop_count == 1 && prod.rhs[0] == "EPS") {
            //     pop_count = 0;
            // }
            
            // Collect children nodes
            std::vector<ASTNodePtr> rhs_nodes;
            for (size_t i = 0; i < pop_count; ++i) {
                rhs_nodes.insert(rhs_nodes.begin(), symbol_stack.top());
                symbol_stack.pop();
                state_stack.pop();
            }
            
            // Create new node
            ASTNodePtr new_node = doReduce(rule_num, rhs_nodes);
            symbol_stack.push(new_node);
            
            // Goto
            int new_state = getGoto(state_stack.top(), prod.lhs);
            if (new_state == -1) {
                error_message_ = "No goto state for " + prod.lhs;
                return false;
            }
            
            state_stack.push(new_state);
            
            // Record reduction
            std::string rhs_str;
            if (prod.rhs.empty()) rhs_str = "$";
            else {
                for (size_t i = 0; i < prod.rhs.size(); ++i) {
                    if (i) rhs_str += " ";
                    rhs_str += prod.rhs[i];
                }
            }
            reduction_sequence_.push_back(prod.lhs + " -> " + rhs_str);
        } else if (action.isAccept()) {
            ast_root_ = symbol_stack.top();

            reduction_records_.clear();
            size_t trace_idx = 0;
            buildStandardReductionTraceFromAST(ast_root_, tokens, trace_idx);

            ReductionRecord record;
            record.stack_top = "Program";
            record.current_input = "EOF";
            record.action = "accept";
            reduction_records_.push_back(std::move(record));
            return true;
        }
    }
}

void Parser::buildStandardReductionTraceFromAST(const ASTNodePtr& node, const std::vector<Token>& tokens, size_t& token_idx) {
    if (!node) return;

    std::string current_input = (token_idx < tokens.size()) ? tokenToLexemeForTrace(tokens[token_idx]) : "EOF";

    ReductionRecord rec;
    rec.current_input = current_input;

    if (node->production_id >= 0) {
        rec.stack_top = node->value.empty() ? node->getTypeName() : node->value;
        rec.action = "reduction";
        rec.rule_id = node->production_id;
        reduction_records_.push_back(std::move(rec));

        for (const auto& child : node->children) {
            buildStandardReductionTraceFromAST(child, tokens, token_idx);
        }
    } else {
        rec.stack_top = (token_idx < tokens.size()) ? tokenToTerminal(tokens[token_idx]) : (node->value.empty() ? node->getTypeName() : node->value);
        rec.action = "move";
        reduction_records_.push_back(std::move(rec));
        if (token_idx < tokens.size()) {
            ++token_idx;
        }
    }
}

void Parser::printReductionSequenceToFile(std::ostream& out) const {
    for (size_t i = 0; i < reduction_records_.size(); ++i) {
        const auto& rec = reduction_records_[i];
        out << "" << (i + 1) << "\t" 
            << rec.stack_top << "#" << rec.current_input << "\t"
            << rec.action;

        if (rec.action == "reduction" && rec.rule_id >= 0 && static_cast<size_t>(rec.rule_id) < productions_.size()) {
            const auto& prod = productions_[rec.rule_id];
            out << " " << rec.rule_id << " (" << prod.lhs << " -> ";
            if (prod.rhs.empty()) {
                out << "$";
            } else {
                for (size_t j = 0; j < prod.rhs.size(); ++j) {
                    if (j) out << ' ';
                    out << prod.rhs[j];
                }
            }
            out << ")";
        }

        out << "\n";
    }
}

void Parser::printTreeToFile(std::ostream& out) const {
    if (ast_root_) {
        printTreeRecursive(*ast_root_, 0, out);
    }
}

void Parser::printTreeRecursive(const ASTNode& node, int indent, std::ostream& out) const {
    std::string indent_str(indent * 2, ' ');
    out << indent_str << node.value;
    if (!node.children.empty()) {
        out << " (" << node.children.size() << " children)\n";
        for (const auto& child : node.children) {
            printTreeRecursive(*child, indent + 1, out);
        }
    } else {
        out << " (leaf)\n";
    }
}