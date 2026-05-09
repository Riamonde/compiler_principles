# SLR 语法分析工作记录

## 1. 背景

为了解决 SLR 分析中的 shift/reduce 冲突，本项目对实验指导书中的文法做了必要改写，实际代码以 [data/grammar.txt](../data/grammar.txt) 为准，不再完全等同于指导书附录文法。

这一步的目标不是“照抄指导书文法”，而是让语法分析器可以稳定生成可用的 SLR 表，并保证后续语法分析、AST 构建和 IR 生成阶段能够顺利接入。

## 2. B 部分工作

主要负责 SLR 表构造和文法数据落盘，核心代码在：

- [lib/slr_table/SLRTableBuilder.h](../lib/slr_table/SLRTableBuilder.h)
- [lib/slr_table/SLRTableBuilder.cpp](../lib/slr_table/SLRTableBuilder.cpp)
- [tools/slr_build_table.cpp](../tools/slr_build_table.cpp)

### 主要职责

- 读取 [data/grammar.txt](../data/grammar.txt)
- 计算 FIRST / FOLLOW 集
- 构造 LR(0) 项目集族
- 生成 SLR Action / Goto 表
- 导出以下文件到 [data/](../data/)：
  - [first_follow.txt](../data/first_follow.txt)
  - [lr0_items.txt](../data/lr0_items.txt)
  - [table.csv](../data/table.csv)

### 重要约定

- `EOF` 作为输入结束符
- `$` 在文法文件中表示空产生式，构表时会被折叠为空 RHS
- 终结符里如果包含 `,`，导出 CSV 时必须做引号转义，否则解析表头会错位
- 如果重新修改了文法，必须重新运行 SLR 构表程序，再重新编译/运行 parser

## 3. C 部分工作

主要负责语法分析驱动、规约日志和 AST 构建，核心代码在：

- [include/Parser.hpp](../include/Parser.hpp)
- [src/parser/Parser.cpp](../src/parser/Parser.cpp)
- [src/parser/main.cpp](../src/parser/main.cpp)
- [include/ASTNodes.h](../include/ASTNodes.h)
- [src/parser/ASTNodes.cpp](../src/parser/ASTNodes.cpp)

### 主要职责

- 读取 [data/table.csv](../data/table.csv) 和 [data/grammar.txt](../data/grammar.txt)
- 按 token 流驱动 SLR 语法分析
- 生成 AST
- 输出规约过程文件和 AST 文件
- 为后续结构化翻译、表达式 IR 翻译提供统一入口

### 当前规约输出格式

规约文件会输出三列：

- 序号
- `栈顶符号#当前输入`
- 动作

其中 `reduction` 会附带产生式编号和具体文法规则，例如：

```text
1	Program#int	reduction 1 (Program -> compUnit EOF)
2	compUnit#int	reduction 2 (compUnit -> topItem compUnit)
3	topItem#int	reduction 4 (topItem -> int Ident topItemTail)
```

`move`、`accept`、`error` 则保持简洁输出。

## 4. 文法改动说明

为了解决 shift/reduce 冲突，实际使用的文法做过以下调整：

- `topItem` 相关前缀二义性已通过提取公共前缀处理
- 顶层声明支持普通变量定义、函数定义和常量声明
- `exp` 已放宽到 `lOrExp`，以支持初始化表达式中出现比较/逻辑表达式
- `constExp` 仍然保留为更窄的算术表达式

结论是：后续所有实现都应以当前仓库中的 [data/grammar.txt](../data/grammar.txt) 为准，不应再直接按指导书原始文法编码。

## 5. 代码使用方法

### 5.1 重新生成 SLR 表

在项目根目录执行：

```powershell
.\build\slr_build_table.exe
```

如果要指定文法文件，也可以直接传参：

```powershell
.\build\slr_build_table.exe data\grammar.txt
```

成功后会重新生成：

- [data/first_follow.txt](../data/first_follow.txt)
- [data/lr0_items.txt](../data/lr0_items.txt)
- [data/table.csv](../data/table.csv)

### 5.2 编译 parser

当前仓库使用 `g++` 直接编译时，可参考：

```powershell
g++ -std=c++17 -O2 -Iinclude -Isrc -Ilib -o build\parser.exe src\parser\main.cpp src\parser\Parser.cpp src\parser\ASTNodes.cpp src\lexer\Lexer.cpp src\lexer\DFA.cpp lib\slr_table\SLRTableBuilder.cpp
```

### 5.3 单文件测试

```powershell
.\build\parser.exe tests\parser_tests\test.c-- -o output\parser_tests
```

默认会读取：

- `data/table.csv`
- `data/grammar.txt`

并输出到 `output/parser_tests/`。

### 5.4 批量测试

```powershell
.\build\parser.exe -b tests\parser_tests -o output\parser_tests
```

常用参数：

- `-t <path>` 指定 SLR 表 CSV
- `-g <path>` 指定文法文件
- `-o <dir>` 指定输出目录
- `-d` 打开调试信息

### 5.5 调试建议

如果需要定位某个 token 的分析过程，可以加 `-d`：

```powershell
.\build\parser.exe tests\parser_tests\test.c-- -d
```

调试输出会打印当前状态、输入 token 和对应动作，适合排查表项、规约编号、goto 跳转等问题。

## 6. 输出文件说明

语法分析成功后，默认会生成：

- `[文件名]_reductions.txt`：规约/移进序列
- `[文件名]_ast.txt`：AST 打印结果
- `[文件名].txt`：主结果文件

如果语法分析失败，则会生成：

- `[文件名]_error.txt`：错误信息

## 7. 给后续结构化和 IR 同学的接口建议

后续负责结构化、表达式 IR 的同学建议直接依赖 AST，不要再从规约动作里反推语义。

推荐接入方式：

- 通过 [include/Parser.hpp](../include/Parser.hpp) 中的 `parse()` 获取分析结果
- 通过 `getAST()` 拿到 AST 根节点
- 通过 `printTreeToFile()` 查看树形结构
- 以当前 [data/grammar.txt](../data/grammar.txt) 和 [data/table.csv](../data/table.csv) 为准，避免和指导书文法直接硬编码冲突

如果后续要继续扩展表达式 IR，优先关注 `exp`、`lOrExp`、`lAndExp`、`eqExp`、`relExp`、`addExp` 这条链路，以及 AST 节点类型是否需要同步扩展。
