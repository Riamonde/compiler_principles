#pragma once

#include <string>
#include <vector>
#include <memory>
#include <iostream>

// 节点类型枚举
enum class NodeType {
    Program, CompUnit, TopItem,
    Decl, ConstDecl, VarDecl, ConstDef, ConstDefTail, VarDef, VarDefTail,
    ConstInitVal, InitVal,
    FuncDef, FuncFParams, FuncFParamsOpt, FuncFParam, FuncFParamTail,
    FuncRParams, FuncRParamsOpt, FuncRParam, FuncRParamTail,
    Block, BlockItemList, BlockItem, Stmt, ExpOpt, ElseOpt,
    Exp, Cond, LVal, PrimaryExp, Number, UnaryExp, UnaryOp,
    MulExp, AddExp, RelExp, EqExp, LAndExp, LOrExp, ConstExp,
    BType, Ident, IntConst, FloatConst, Operator, EPS
};

// AST 节点类
class ASTNode {
public:
    NodeType node_type;
    std::string value;
    int production_id;
    std::vector<std::shared_ptr<ASTNode>> children;
    
    ASTNode(NodeType type, const std::string& val = "", int prod_id = -1);
    virtual ~ASTNode() = default;
    void addChild(std::shared_ptr<ASTNode> child);
    void print(int indent = 0) const;
    std::string getTypeName() const;
};

using ASTNodePtr = std::shared_ptr<ASTNode>;

// 全局函数声明
void printTree(const ASTNodePtr& root);