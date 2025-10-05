#ifndef CNF_PARSER_H // 防止头文件被重复包含
#define CNF_PARSER_H

#include "data_structures.h" // 包含数据结构的定义

// 函数声明

// 创建空子句
Clause* create_empty_clause();
// 向子句添加文字
bool add_literal_to_clause(Clause* clause, Literal lit);
// 销毁子句
void destroy_clause(Clause* clause);
// 解析 CNF 文件
CNFFormula* parse_cnf_file(const char* filepath);
// 销毁公式
void destroy_formula(CNFFormula* formula);
// 验证并打印公式（调试用）
void verify_and_print_formula(CNFFormula* formula);

#endif // 结束 #ifndef CNF_PARSER_H