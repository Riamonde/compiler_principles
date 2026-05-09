#include "../../include/ASTNodes.h"
#include <iostream>
#include <iomanip>

ASTNode::ASTNode(NodeType type, const std::string& val, int prod_id)
    : node_type(type), value(val), production_id(prod_id) {}

void ASTNode::addChild(ASTNodePtr child) {
    children.push_back(child);
}

std::string ASTNode::getTypeName() const {
    switch (node_type) {
        case NodeType::Program: return "Program";
        case NodeType::CompUnit: return "CompUnit";
        case NodeType::TopItem: return "TopItem";
        case NodeType::Decl: return "Decl";
        case NodeType::ConstDecl: return "ConstDecl";
        case NodeType::VarDecl: return "VarDecl";
        case NodeType::ConstDef: return "ConstDef";
        case NodeType::ConstDefTail: return "ConstDefTail";
        case NodeType::VarDef: return "VarDef";
        case NodeType::VarDefTail: return "VarDefTail";
        case NodeType::ConstInitVal: return "ConstInitVal";
        case NodeType::InitVal: return "InitVal";
        case NodeType::FuncDef: return "FuncDef";
        case NodeType::FuncFParams: return "FuncFParams";
        case NodeType::FuncFParamsOpt: return "FuncFParamsOpt";
        case NodeType::FuncFParam: return "FuncFParam";
        case NodeType::FuncFParamTail: return "FuncFParamTail";
        case NodeType::FuncRParams: return "FuncRParams";
        case NodeType::FuncRParamsOpt: return "FuncRParamsOpt";
        case NodeType::FuncRParam: return "FuncRParam";
        case NodeType::FuncRParamTail: return "FuncRParamTail";
        case NodeType::Block: return "Block";
        case NodeType::BlockItemList: return "BlockItemList";
        case NodeType::BlockItem: return "BlockItem";
        case NodeType::Stmt: return "Stmt";
        case NodeType::ExpOpt: return "ExpOpt";
        case NodeType::ElseOpt: return "ElseOpt";
        case NodeType::Exp: return "Exp";
        case NodeType::Cond: return "Cond";
        case NodeType::LVal: return "LVal";
        case NodeType::PrimaryExp: return "PrimaryExp";
        case NodeType::Number: return "Number";
        case NodeType::UnaryExp: return "UnaryExp";
        case NodeType::UnaryOp: return "UnaryOp";
        case NodeType::MulExp: return "MulExp";
        case NodeType::AddExp: return "AddExp";
        case NodeType::RelExp: return "RelExp";
        case NodeType::EqExp: return "EqExp";
        case NodeType::LAndExp: return "LAndExp";
        case NodeType::LOrExp: return "LOrExp";
        case NodeType::ConstExp: return "ConstExp";
        case NodeType::BType: return "BType";
        case NodeType::Ident: return "Ident";
        case NodeType::IntConst: return "IntConst";
        case NodeType::FloatConst: return "FloatConst";
        case NodeType::Operator: return "Operator";
        case NodeType::EPS: return "EPS";
        default: return "Unknown";
    }
}

void ASTNode::print(int indent) const {
    std::string indent_str(indent * 2, ' ');
    
    if (node_type == NodeType::EPS) {
        std::cout << indent_str << "EPS" << std::endl;
        return;
    }
    
    std::cout << indent_str << getTypeName();
    
    if (!value.empty()) {
        std::cout << ": " << value;
    }
    
    if (production_id >= 0) {
        std::cout << " [r" << production_id << "]";
    }
    
    std::cout << std::endl;
    
    for (const auto& child : children) {
        if (child) {
            child->print(indent + 1);
        }
    }
}

void printTree(const ASTNodePtr& root) {
    if (!root) {
        std::cout << "AST is empty!" << std::endl;
        return;
    }
    std::cout << "=== Abstract Syntax Tree ===" << std::endl;
    root->print(0);
    std::cout << "===========================" << std::endl;
}