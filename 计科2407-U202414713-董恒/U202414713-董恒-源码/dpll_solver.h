#ifndef DPLL_SOLVER_H // 防止头文件被重复包含
#define DPLL_SOLVER_H

#include "data_structures.h" // 包含数据结构和结果的定义

// 函数声明

// DPLL 求解主函数
SATResult* dpll_solve(CNFFormula* formula);
// 销毁 SAT 求解结果
void destroy_sat_result(SATResult* result);

#endif // 结束 #ifndef DPLL_SOLVER_H