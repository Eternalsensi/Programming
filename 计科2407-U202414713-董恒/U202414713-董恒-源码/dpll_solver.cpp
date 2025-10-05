#include "dpll_solver.h"
#include "cnf_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>  // 用于计时
#include <math.h>  
#include <limits.h> // 用于 INT_MAX


// 求解器状态结构体
typedef struct {
    int num_variables;       // 变量总数
    int* assignment;         // 当前赋值数组 (-1: 未赋值, 0: 假, 1: 真)
    CNFFormula* formula;     // 要求解的 CNF 公式
} Solver;

// MOM  启发式所需的数据结构
typedef struct {
    int* pos_count;         // 记录每个变量作为正文字出现在当前最小子句中的次数
    int* neg_count;         // 记录每个变量作为负文字出现在当前最小子句中的次数
    int min_clause_size;    // 当前未满足子句的最小大小（未赋值的文字数量）
} MOMData;

// 函数声明 (static 表示这些函数只在当前文件内可见)
static Solver* create_solver(CNFFormula* formula);
static void destroy_solver(Solver* solver);
static MOMData* create_mom_data(int num_vars);
static void destroy_mom_data(MOMData* mom_data);
static void update_mom_data(Solver* solver, MOMData* mom_data);
static int choose_variable(Solver* solver, MOMData* mom_data);
static int evaluate_literal(int literal, int* assignment);
static int is_clause_satisfied(Clause* clause, int* assignment);
static int unit_propagate(Solver* solver);
static int pure_literal_elimination(Solver* solver);
static int dpll_solve_recursive(Solver* solver, MOMData* mom_data);

/**
 * @brief 创建并初始化一个求解器
 * @param formula 要求解的 CNF 公式
 * @return Solver* 指向新创建的求解器的指针，失败返回 NULL
 */
static Solver* create_solver(CNFFormula* formula) {
    Solver* solver = (Solver*)malloc(sizeof(Solver));
    if (!solver) return NULL;

    solver->num_variables = formula->num_vars;
    solver->formula = formula;

    // 分配赋值数组，大小为 num_vars + 1，索引 1..num_vars 对应变量 1..num_vars
    solver->assignment = (int*)malloc((formula->num_vars + 1) * sizeof(int));
    if (!solver->assignment) {
        free(solver);
        return NULL;
    }

    // 初始化所有变量为未赋值 (-1)
    for (int i = 0; i <= formula->num_vars; i++) {
        solver->assignment[i] = -1;
    }

    return solver;
}

/**
 * @brief 销毁求解器，释放内存
 * @param solver 要销毁的求解器
 */
static void destroy_solver(Solver* solver) {
    if (!solver) return;
    if (solver->assignment) free(solver->assignment);
    free(solver);
}

/**
 * @brief 创建并初始化 MOM 启发式数据结构
 * @param num_vars 变量数量
 * @return MOMData* 指向新创建的 MOMData 的指针，失败返回 NULL
 */
static MOMData* create_mom_data(int num_vars) {
    MOMData* mom_data = (MOMData*)malloc(sizeof(MOMData));
    if (!mom_data) return NULL;

    // 分配并初始化正负文字计数数组
    mom_data->pos_count = (int*)calloc(num_vars + 1, sizeof(int)); // calloc 会初始化为0
    mom_data->neg_count = (int*)calloc(num_vars + 1, sizeof(int));

    if (!mom_data->pos_count || !mom_data->neg_count) {
        // 分配失败，清理已分配的内存
        if (mom_data->pos_count) free(mom_data->pos_count);
        if (mom_data->neg_count) free(mom_data->neg_count);
        free(mom_data);
        return NULL;
    }

    mom_data->min_clause_size = INT_MAX; // 初始化为最大整数
    return mom_data;
}

/**
 * @brief 销毁 MOMData，释放内存
 * @param mom_data 要销毁的 MOMData
 */
static void destroy_mom_data(MOMData* mom_data) {
    if (!mom_data) return;
    if (mom_data->pos_count) free(mom_data->pos_count);
    if (mom_data->neg_count) free(mom_data->neg_count);
    free(mom_data);
}

/**
 * @brief 更新 MOM 启发式所需的统计数据（最小子句大小和各变量在最小子句中的出现次数）
 * @param solver 求解器状态
 * @param mom_data MOM 数据结构
 */
static void update_mom_data(Solver* solver, MOMData* mom_data) {
    // 重置计数和最小子句大小
    for (int i = 1; i <= solver->num_variables; i++) {
        mom_data->pos_count[i] = 0;
        mom_data->neg_count[i] = 0;
    }
    mom_data->min_clause_size = INT_MAX;

    // 第一遍遍历：找到当前未满足子句的最小大小（未赋值文字的数量）
    Clause* clause = solver->formula->clause_list;
    while (clause) {
        // 跳过已满足的子句
        if (is_clause_satisfied(clause, solver->assignment) == 1) {
            clause = clause->next;
            continue;
        }

        // 计算当前子句的未赋值文字数量
        int unassigned_count = 0;
        ClauseNode* node = clause->head;
        while (node) {
            int var = abs(node->lit);
            if (solver->assignment[var] == -1) { // 文字对应的变量未赋值
                unassigned_count++;
            }
            node = node->next;
        }

        // 更新最小子句大小（只考虑包含未赋值文字的子句）
        if (unassigned_count > 0 && unassigned_count < mom_data->min_clause_size) {
            mom_data->min_clause_size = unassigned_count;
        }
        clause = clause->next;
    }

    // 第二遍遍历：统计所有大小等于最小子句大小的子句中，各未赋值文字的出现次数
    clause = solver->formula->clause_list;
    while (clause) {
        // 跳过已满足的子句
        if (is_clause_satisfied(clause, solver->assignment) == 1) {
            clause = clause->next;
            continue;
        }

        // 再次计算当前子句的未赋值文字数量
        int unassigned_count = 0;
        ClauseNode* node = clause->head;
        while (node) {
            int var = abs(node->lit);
            if (solver->assignment[var] == -1) {
                unassigned_count++;
            }
            node = node->next;
        }

        // 如果当前子句的大小等于最小子句大小，则统计其中的文字
        if (unassigned_count == mom_data->min_clause_size) {
            node = clause->head;
            while (node) {
                int var = abs(node->lit);
                if (solver->assignment[var] == -1) { // 只统计未赋值的文字
                    if (node->lit > 0) {
                        mom_data->pos_count[var]++; // 正文字计数增加
                    } else {
                        mom_data->neg_count[var]++; // 负文字计数增加
                    }
                }
                node = node->next;
            }
        }
        clause = clause->next;
    }
}

/**
 * @brief 使用 MOM 启发式策略选择下一个要分支的变量
 * @param solver 求解器状态
 * @param mom_data MOM 数据结构（如果为 NULL，则使用简单策略：选择第一个未赋值的变量）
 * @return int 选择的分支变量编号（1..num_vars），如果没有未赋值变量则返回 0
 */
static int choose_variable(Solver* solver, MOMData* mom_data) {
    if (!mom_data) {
        // 简单的回退策略：选择第一个未赋值的变量
        for (int i = 1; i <= solver->num_variables; i++) {
            if (solver->assignment[i] == -1) {
                return i;
            }
        }
        return 0; // 没有更多变量
    }

    // 更新 MOM 统计数据
    update_mom_data(solver, mom_data);

    // 使用 MOM 策略选择变量：选择在最小子句中出现次数最多的变量
    // MOM 启发式分数: (f(x) + f(~x)) * 2^k + f(x) * f(~x)，这里 k=1（权重因子），简化为下面的公式
    int best_var = 0;
    double best_score = -1.0;

    for (int i = 1; i <= solver->num_variables; i++) {
        // 只考虑未赋值且在最小子句中出现过的变量
        if (solver->assignment[i] == -1 &&
            (mom_data->pos_count[i] > 0 || mom_data->neg_count[i] > 0)) {
            // 计算 MOM 启发式分数
            double score = (mom_data->pos_count[i] + mom_data->neg_count[i]) * 2.0 +
                mom_data->pos_count[i] * mom_data->neg_count[i];

            if (score > best_score) {
                best_score = score;
                best_var = i;
            }
        }
    }

    if (best_var != 0) {
        return best_var;
    }

    // 如果没有变量在最小子句中出现（可能最小子句大小为0？），回退到简单策略
    for (int i = 1; i <= solver->num_variables; i++) {
        if (solver->assignment[i] == -1) {
            return i;
        }
    }

    return 0; // 没有更多变量
}

/**
 * @brief 评估一个文字在当前赋值下的值
 * @param literal 要评估的文字
 * @param assignment 当前的赋值数组
 * @return int 文字的值：1为真，0为假，-1为未确定（变量未赋值）
 */
static int evaluate_literal(int literal, int* assignment) {
    int var = abs(literal); // 获取文字对应的变量编号
    if (assignment[var] == -1) {
        return -1; // 变量未赋值，文字值未确定
    }

    if (literal > 0) {
        return assignment[var]; // 正文字：变量的值即为文字的值
    } else {
        return 1 - assignment[var]; // 负文字：变量的值取反即为文字的值
    }
}

/**
 * @brief 检查子句在当前赋值下是否满足
 * @param clause 要检查的子句
 * @param assignment 当前的赋值数组
 * @return int 子句状态：1为满足（至少一个文字为真），0为不满足（所有文字为假），-1为未确定（有未赋值文字且尚无文字为真）
 */
static int is_clause_satisfied(Clause* clause, int* assignment) {
    int has_true = 0;      // 是否有真文字
    int has_unknown = 0;   // 是否有未赋值文字

    ClauseNode* node = clause->head;
    while (node) {
        int val = evaluate_literal(node->lit, assignment);
        if (val == 1) {
            has_true = 1;    // 找到真文字，子句立即满足
            break;
        } else if (val == -1) {
            has_unknown = 1; // 存在未赋值文字，子句可能在未来满足
        }
        node = node->next;
    }

    if (has_true) {
        return 1;  // 子句满足
    } else if (has_unknown) {
        return -1; // 子句未确定
    } else {
        return 0;  // 子句不满足（所有文字都已赋值且都为假）
    }
}

/**
 * @brief 单位传播过程。查找并处理单位子句（只有一个未赋值文字的子句），强制该文字为真。
 * @param solver 求解器状态
 * @return int 1表示成功完成单位传播，0表示发现冲突（存在空子句）
 */
static int unit_propagate(Solver* solver) {
    int changed = 1; // 标志位，表示本轮传播是否改变了赋值
    while (changed) {
        changed = 0; // 假设本轮不会有变化

        Clause* clause = solver->formula->clause_list;
        while (clause) {
            int unassigned_count = 0;   // 当前子句中未赋值文字的数量
            int unassigned_literal = 0; // 记录找到的未赋值文字（如果只有一个）
            int satisfied = 0;          // 标记子句是否已满足

            // 遍历子句中的所有文字
            ClauseNode* node = clause->head;
            while (node) {
                int val = evaluate_literal(node->lit, solver->assignment);
                if (val == 1) {
                    satisfied = 1; // 子句已满足，无需进一步检查
                    break;
                } else if (val == -1) {
                    unassigned_count++;
                    unassigned_literal = node->lit; // 记录最后一个遇到的未赋值文字
                }
                node = node->next;
            }

            // 如果子句已经满足，检查下一个子句
            if (satisfied) {
                clause = clause->next;
                continue;
            }

            // 如果没有未赋值文字但子句未满足（所有文字为假），产生冲突
            if (unassigned_count == 0) {
                return 0; // 冲突
            }

            // 如果是单位子句（只有一个未赋值文字），强制该变量取值以使子句满足
            if (unassigned_count == 1) {
                int var = abs(unassigned_literal);
                int value = (unassigned_literal > 0) ? 1 : 0; // 文字为正则变量为真，为负则变量为假
                solver->assignment[var] = value; // 赋值
                changed = 1; // 标记赋值已改变，需要重新检查所有子句
                break; // 跳出当前子句循环，重新开始检查所有子句（因为赋值可能影响其他单位子句）
            }

            clause = clause->next;
        }
    }
    return 1; // 成功完成单位传播，未发现冲突
}

/**
 * @brief 纯文字消除过程。查找纯文字（在整个公式中只以一种极性出现的变量）并为其赋值。
 * @param solver 求解器状态
 * @return int 1表示成功消除了至少一个纯文字，0表示没有变化
 */
static int pure_literal_elimination(Solver* solver) {
    int changed = 0; // 标志位，表示是否消除了纯文字

    // 创建数组记录每个未赋值变量的正负出现情况（在未满足的子句中）
    int* positive_occurrence = (int*)calloc(solver->num_variables + 1, sizeof(int));
    int* negative_occurrence = (int*)calloc(solver->num_variables + 1, sizeof(int));

    if (!positive_occurrence || !negative_occurrence) {
        if (positive_occurrence) free(positive_occurrence);
        if (negative_occurrence) free(negative_occurrence);
        return 0; // 内存分配失败
    }

    // 遍历所有子句，统计每个变量的正负出现情况（只考虑未满足子句中的未赋值变量）
    Clause* clause = solver->formula->clause_list;
    while (clause) {
        // 跳过已满足的子句（纯文字定义只考虑未满足的子句）
        if (is_clause_satisfied(clause, solver->assignment) == 1) {
            clause = clause->next;
            continue;
        }

        ClauseNode* node = clause->head;
        while (node) {
            int var = abs(node->lit);
            if (solver->assignment[var] == -1) { // 只考虑未赋值的变量
                if (node->lit > 0) {
                    positive_occurrence[var] = 1; // 标记变量以正形式出现
                } else {
                    negative_occurrence[var] = 1; // 标记变量以负形式出现
                }
            }
            node = node->next;
        }
        clause = clause->next;
    }

    // 查找纯文字并赋值：如果一个变量只以一种极性出现，则可以安全地为其赋值使其所在子句满足
    for (int i = 1; i <= solver->num_variables; i++) {
        if (solver->assignment[i] == -1) { // 只处理未赋值变量
            if (positive_occurrence[i] && !negative_occurrence[i]) {
                // 只以正形式出现，设为真可以使所有包含它的子句满足
                solver->assignment[i] = 1;
                changed = 1;
            } else if (!positive_occurrence[i] && negative_occurrence[i]) {
                // 只以负形式出现，设为假可以使所有包含它的子句满足
                solver->assignment[i] = 0;
                changed = 1;
            }
            // 如果正负都出现，则不是纯文字
        }
    }

    free(positive_occurrence);
    free(negative_occurrence);
    return changed; // 返回是否发生了改变
}

/**
 * @brief DPLL 算法的递归求解函数
 * @param solver 求解器状态
 * @param mom_data MOM 启发式数据结构
 * @return int 1表示在当前分支下公式可满足，0表示不可满足
 */
static int dpll_solve_recursive(Solver* solver, MOMData* mom_data) {
    // 1. 单位传播
    if (!unit_propagate(solver)) {
        return 0; // 单位传播发现冲突，当前分支不可满足
    }

    // 2. 纯文字消除（循环进行，因为纯文字消除可能产生新的单位子句）
    while (pure_literal_elimination(solver)) {
        // 纯文字消除后可能产生新的单位子句，所以需要再次进行单位传播
        if (!unit_propagate(solver)) {
            return 0; // 单位传播发现冲突
        }
    }

    // 3. 检查是否所有子句都满足
    int all_satisfied = 1;
    Clause* clause = solver->formula->clause_list;
    while (clause) {
        int satisfied = is_clause_satisfied(clause, solver->assignment);
        if (satisfied != 1) { // 找到未满足的子句
            all_satisfied = 0;
            break;
        }
        clause = clause->next;
    }
    if (all_satisfied) {
        return 1; // 所有子句都已满足，公式可满足
    }

    // 4. 分支：选择一个变量进行赋值尝试
    int var = choose_variable(solver, mom_data);
    if (var == 0) {
        // 没有更多变量可选，但并非所有子句都满足（可能由于纯文字或单位传播的某些边界情况？）
        // 这通常意味着不可满足，但严格来说应该检查是否所有子句都满足。
        // 上面的检查已经做了，所以这里返回 0 是安全的。
        return 0;
    }

    // 保存当前的赋值状态，以便回溯
    int* saved_assignment = (int*)malloc((solver->num_variables + 1) * sizeof(int));
    if (!saved_assignment) {
        return 0; // 内存分配失败，视为不可满足
    }
    memcpy(saved_assignment, solver->assignment, (solver->num_variables + 1) * sizeof(int));

    // 首先尝试 var = true (1)
    solver->assignment[var] = 1;
    if (dpll_solve_recursive(solver, mom_data)) {
        free(saved_assignment);
        return 1; // 分支 var=true 可满足，返回成功
    }

    // 回溯：恢复赋值状态
    memcpy(solver->assignment, saved_assignment, (solver->num_variables + 1) * sizeof(int));

    // 然后尝试 var = false (0)
    solver->assignment[var] = 0;
    if (dpll_solve_recursive(solver, mom_data)) {
        free(saved_assignment);
        return 1; // 分支 var=false 可满足，返回成功
    }

    // 回溯：恢复赋值状态
    memcpy(solver->assignment, saved_assignment, (solver->num_variables + 1) * sizeof(int));
    free(saved_assignment);

    // 两个分支都不可满足
    return 0;
}

/**
 * @brief DPLL 求解器的主函数
 * @param formula 要求解的 CNF 公式
 * @return SATResult* 指向求解结果的指针，包含可满足性和赋值（如果可满足），失败返回 NULL
 */
SATResult* dpll_solve(CNFFormula* formula) {
    if (!formula) return NULL;

    // 创建求解器
    Solver* solver = create_solver(formula);
    if (!solver) return NULL;

    // （可选）创建 MOM 启发式数据结构
    MOMData* mom_data = create_mom_data(formula->num_vars);

    // 创建结果结构
    SATResult* result = (SATResult*)malloc(sizeof(SATResult));
    if (!result) {
        destroy_solver(solver);
        if (mom_data) destroy_mom_data(mom_data);
        return NULL;
    }

    // 分配结果中的赋值数组
    result->assignment = (int*)malloc((formula->num_vars + 1) * sizeof(int));
    if (!result->assignment) {
        free(result);
        destroy_solver(solver);
        if (mom_data) destroy_mom_data(mom_data);
        return NULL;
    }

    // 初始化结果赋值数组为未赋值
    for (int i = 0; i <= formula->num_vars; i++) {
        result->assignment[i] = -1;
    }

    // 记录开始时间
    clock_t start = clock();

    // 调用递归求解函数
    result->is_satisfiable = dpll_solve_recursive(solver, mom_data);

    // 记录结束时间并计算耗时
    clock_t end = clock();
    result->solve_time_ms = ((double)(end - start) / CLOCKS_PER_SEC) * 1000;

    // 如果可满足，从求解器复制最终的赋值结果
    if (result->is_satisfiable) {
        for (int i = 1; i <= formula->num_vars; i++) {
            result->assignment[i] = solver->assignment[i];
        }
    }

    // 清理求解过程中使用的内存
    destroy_solver(solver);
    if (mom_data) destroy_mom_data(mom_data);
    return result; // 返回求解结果
}

/**
 * @brief 销毁 SAT 求解结果，释放内存
 * @param result 要销毁的 SATResult
 */
void destroy_sat_result(SATResult* result) {
    if (result) {
        if (result->assignment) free(result->assignment);
        free(result);
    }
}