#pragma once

#include "Token.hpp"
#include "ASTNodes.h"
#include <string>
#include <vector>
#include <stack>
#include <map>
#include <ostream>

struct ReductionRecord {
    std::string stack_top;      // 栈顶符号
    std::string current_input;  // 面临输入符号
    std::string action;         // 执行动作
    int rule_id = -1;           // 规约使用的产生式编号
};

class Parser {
public:
    Parser();
    ~Parser();
    
    bool loadTable(const std::string& table_path);
    bool loadGrammar(const std::string& grammar_path);
    bool parse(const std::vector<Token>& tokens);
    
    ASTNodePtr getAST() const { return ast_root_; }
    const std::vector<std::string>& getReductionSequence() const { return reduction_sequence_; }
    const std::vector<ReductionRecord>& getDetailedReductionSequence() const { return reduction_records_; }
    void printReductionSequence() const;
    void printReductionSequenceToFile(std::ostream& out) const;
    void printTree() const;
    void printTreeToFile(std::ostream& out) const;
    std::string getErrorMessage() const { return error_message_; }
    void setDebugMode(bool debug) { debug_mode_ = debug; }
    
private:
    struct ActionEntry {
        char action_type;
        int value;
        ActionEntry(char t = 'e', int v = -1) : action_type(t), value(v) {}
        bool isShift() const { return action_type == 's'; }
        bool isReduce() const { return action_type == 'r'; }
        bool isAccept() const { return action_type == 'a'; }
        bool isError() const { return action_type == 'e'; }
    };
    
    struct Production {
        std::string lhs;
        std::vector<std::string> rhs;
    };
    
    bool loadTableFromCSV(const std::string& path);
    ActionEntry getAction(int state, const std::string& terminal) const;
    int getGoto(int state, const std::string& nonterminal) const;
    ASTNodePtr doReduce(int prod_id, const std::vector<ASTNodePtr>& rhs_nodes);
    std::string tokenToTerminal(const Token& token) const;
    std::string tokenToLexemeForTrace(const Token& token) const;
    std::string getStackTop() const;
    void printTreeRecursive(const ASTNode& node, int indent, std::ostream& out) const;

    void buildStandardReductionTraceFromAST(const ASTNodePtr& node, const std::vector<Token>& tokens, size_t& token_idx);
    
    std::map<int, std::map<std::string, ActionEntry>> action_table_;
    std::map<int, std::map<std::string, int>> goto_table_;
    std::vector<std::string> terminals_;
    std::vector<std::string> non_terminals_;
    std::vector<Production> productions_;
    std::stack<int> state_stack_;
    std::stack<ASTNodePtr> symbol_stack_;
    ASTNodePtr ast_root_;
    std::vector<std::string> reduction_sequence_;
    std::vector<ReductionRecord> reduction_records_;
    std::vector<int> applied_reduction_rules_;
    std::string error_message_;
    bool debug_mode_ = false;
};