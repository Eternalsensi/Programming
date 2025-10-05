#include "sudoku.h"
#include "cnf_parser.h"
#include "dpll_solver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// 定义百分号数独的额外区域。
// 每个区域是一个包含9个位置的数组，每个位置用一个数字表示(row * 9 + col)。
// 注释中提到的“上窗”和“下窗”是百分号数独常见的额外约束区域。
const int percent_regions[12][9] = {
    // 主对角线 (0,0), (1,1), ... (8,8)
    {0, 10, 20, 30, 40, 50, 60, 70, 80}, // 注意：0=0*9+0, 10=1*9+1, ... 80=8*9+8
    // 副对角线 (0,8), (1,7), ... (8,0)
    {8, 16, 24, 32, 40, 48, 56, 64, 72}, // 8=0*9+8, 16=1*9+7, ... 72=8*9+0
    // 上窗 (行1-3, 列1-3) -> 索引 (1,1) 到 (3,3)
    {10, 11, 12, 19, 20, 21, 28, 29, 30}, // 10=1*9+1, 11=1*9+2, ... 30=3*9+3
    // 下窗 (行5-7, 列5-7) -> 索引 (5,5) 到 (7,7)
    {50, 51, 52, 59, 60, 61, 68, 69, 70}, // 50=5*9+5, ... 70=7*9+7
    // 以下区域未使用，填充0
    {0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0}
};


/**
 * @brief 使用回溯法找到数独的所有解（递归辅助函数）
 * @param sudoku 数独
 * @param row 当前行
 * @param col 当前列
 * @param count 解的数量计数器
 */
static void find_all_solutions(Sudoku* sudoku, int row, int col, int* count) {
    if (*count > 1) return; // 如果已经找到超过一个解，提前终止

    if (row == SIZE) {
        (*count)++;
        return;
    }
    if (col == SIZE) {
        find_all_solutions(sudoku, row + 1, 0, count);
        return;
    }
    if (sudoku->grid[row][col] != 0) {
        find_all_solutions(sudoku, row, col + 1, count);
        return;
    }

    for (int num = 1; num <= SIZE; num++) {
        if (is_valid_placement(sudoku, row, col, num)) {
            sudoku->grid[row][col] = num;
            find_all_solutions(sudoku, row, col + 1, count);
            sudoku->grid[row][col] = 0;
            
            if (*count > 1) return; // 提前终止
        }
    }
}
/**
 * @brief 检查数独是否有唯一解
 * @param sudoku 要检查的数独
 * @return bool 有唯一解返回 true，否则返回 false
 */
bool has_unique_solution(Sudoku* sudoku) {
    // 创建数独的副本
    Sudoku* temp = create_empty_sudoku(sudoku->type);
    if (!temp) return false;
    memcpy(temp->grid, sudoku->grid, sizeof(sudoku->grid));

    // 使用回溯法找到所有解
    int solution_count = 0;
    find_all_solutions(temp, 0, 0, &solution_count);

    destroy_sudoku(temp);
    return solution_count == 1;
}
/**
 * @brief 创建一个指定类型的空数独（所有格为0）
 * @param type 数独类型
 * @return Sudoku* 指向新数独的指针，失败返回NULL
 */
Sudoku* create_empty_sudoku(SudokuType type) {
    Sudoku* sudoku = (Sudoku*)malloc(sizeof(Sudoku));
    if (!sudoku) return NULL;
    for (int i = 0; i < SIZE; i++) {
        for (int j = 0; j < SIZE; j++) {
            sudoku->grid[i][j] = 0; // 初始化所有格子为0（空）
        }
    }
    sudoku->type = type;
    return sudoku;
}

/**
 * @brief 销毁数独，释放内存
 * @param sudoku 要销毁的数独
 */
void destroy_sudoku(Sudoku* sudoku) {
    free(sudoku);
}

/**
 * @brief 计算数独格子(i, j)填数字k对应的CNF变量编号
 * @details 变量编号规则: row * 81 + col * 9 + num
 *          这样每个格子-数字组合都有唯一变量号，范围通常是1到729（9*9*9）
 * @param row 行号 (0-based)
 * @param col 列号 (0-based)
 * @param num 数字 (1-9)
 * @return int CNF变量编号
 */
int var_index(int row, int col, int num) {
    return row * 81 + col * 9 + num;
}

/**
 * @brief 检查在数独的指定位置放置某个数字是否有效（符合数独规则和百分号数独的额外规则）
 * @param sudoku 数独
 * @param row 行号 (0-based)
 * @param col 列号 (0-based)
 * @param num 要放置的数字 (1-9)
 * @return bool 有效返回 true，无效返回 false
 */
bool is_valid_placement(Sudoku* sudoku, int row, int col, int num) {
    // 1. 检查行
    for (int j = 0; j < SIZE; j++) {
        if (sudoku->grid[row][j] == num) return false;
    }

    // 2. 检查列
    for (int i = 0; i < SIZE; i++) {
        if (sudoku->grid[i][col] == num) return false;
    }

    // 3. 检查3x3宫格
    int box_row = (row / 3) * 3;
    int box_col = (col / 3) * 3;
    for (int i = box_row; i < box_row + 3; i++) {
        for (int j = box_col; j < box_col + 3; j++) {
            if (sudoku->grid[i][j] == num) return false;
        }
    }

    // 4. 如果是百分号数独，检查额外约束
    if (sudoku->type == PERCENT_SUDOKU) {
        // 4.1 检查主对角线 (row == col)
        if (row == col) {
            for (int i = 0; i < SIZE; i++) {
                if (i != row && sudoku->grid[i][i] == num) return false;
            }
        }

        // 4.2 检查副对角线 (row + col == SIZE - 1)
        if (row + col == SIZE - 1) {
            for (int i = 0; i < SIZE; i++) {
                int j = SIZE - 1 - i;
                if (i != row && sudoku->grid[i][j] == num) return false;
            }
        }

        // 4.3 检查上窗 (行1-3, 列1-3) -> 索引 1,1 到 3,3
        if (row >= 1 && row <= 3 && col >= 1 && col <= 3) {
            for (int i = 1; i <= 3; i++) {
                for (int j = 1; j <= 3; j++) {
                    if ((i != row || j != col) && sudoku->grid[i][j] == num) return false;
                }
            }
        }

        // 4.4 检查下窗 (行5-7, 列5-7) -> 索引 5,5 到 7,7
        if (row >= 5 && row <= 7 && col >= 5 && col <= 7) {
            for (int i = 5; i <= 7; i++) {
                for (int j = 5; j <= 7; j++) {
                    if ((i != row || j != col) && sudoku->grid[i][j] == num) return false;
                }
            }
        }
    }

    return true; // 所有检查通过， placement 有效
}

/**
 * @brief 使用回溯法求解数独的辅助函数（递归）
 * @param sudoku 数独
 * @param row 当前行号 (0-based)
 * @param col 当前列号 (0-based)
 * @return bool 找到解返回 true，否则返回 false
 */
static bool solve_sudoku_backtrack(Sudoku* sudoku, int row, int col) {
    if (row == SIZE) return true; // 已处理完所有行，求解成功
    if (col == SIZE) return solve_sudoku_backtrack(sudoku, row + 1, 0); // 当前行处理完，转到下一行
    if (sudoku->grid[row][col] != 0) return solve_sudoku_backtrack(sudoku, row, col + 1); // 当前格已填数字，处理下一格

    // 随机打乱数字尝试顺序，提高生成不同谜题的效率
    int nums[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    for (int i = 0; i < 9; i++) {
        int j = i + rand() % (9 - i);
        int temp = nums[i];
        nums[i] = nums[j];
        nums[j] = temp;
    }

    // 尝试在当前格放置每一个数字
    for (int i = 0; i < SIZE; i++) {
        int num = nums[i];
        if (is_valid_placement(sudoku, row, col, num)) {
            sudoku->grid[row][col] = num; // 放置数字
            if (solve_sudoku_backtrack(sudoku, row, col + 1)) return true; // 递归尝试下一格
            sudoku->grid[row][col] = 0; // 回溯，撤销放置
        }
    }

    return false; // 当前格所有数字尝试均失败
}

/**
 * @brief 使用回溯法求解数独
 * @param sudoku 数独（会被修改为解）
 * @return bool 找到解返回 true，否则返回 false
 */
bool solve_sudoku(Sudoku* sudoku) {
    return solve_sudoku_backtrack(sudoku, 0, 0);
}

/**
 * @brief 打印数独到控制台
 * @param sudoku 要打印的数独
 */
void print_sudoku(Sudoku* sudoku) {
    if (!sudoku) return;
    printf("类型: %s\n", sudoku->type == NORMAL_SUDOKU ? "普通数独" : "百分号数独");
    // 使用 ASCII 字符绘制边框
    printf("  +-------+-------+-------+\n");
    for (int i = 0; i < SIZE; i++) {
        printf("  |");
        for (int j = 0; j < SIZE; j++) {
            if (sudoku->grid[i][j] == 0) printf(" .");
            else printf(" %d", sudoku->grid[i][j]);
            if (j == 2 || j == 5) printf(" |"); // 垂直分隔线
        }
        printf(" |\n");
        if (i == 2 || i == 5) printf("  +-------+-------+-------+\n"); // 水平分隔线
    }
    printf("  +-------+-------+-------+\n\n");
}

/**
 * @brief 将数独转换为 CNF 公式（内存结构）
 * @param sudoku 数独（包含预设值）
 * @return CNFFormula* 指向生成的 CNF 公式的指针，失败返回 NULL
 */
static CNFFormula* sudoku_to_cnf_formula(Sudoku* sudoku) {
    if (!sudoku) return NULL;

    CNFFormula* formula = (CNFFormula*)malloc(sizeof(CNFFormula));
    if (!formula) return NULL;
    formula->num_vars = SIZE * SIZE * SIZE; // 变量总数：9*9*9 = 729
    formula->num_clauses = 0; // 初始化子句计数
    formula->clause_list = NULL; // 初始化子句链表

    Clause* last_clause = NULL; // 跟踪链表尾部

    // --- 基本数独约束 ---

    // 约束 1: 每个单元格至少有一个数字 (9个文字的子句，共81条)
    for (int i = 0; i < SIZE; i++) {
        for (int j = 0; j < SIZE; j++) {
            Clause* clause = create_empty_clause();
            if (!clause) { goto error_cleanup; }
            for (int k = 1; k <= SIZE; k++) {
                add_literal_to_clause(clause, var_index(i, j, k));
            }
            // 将子句添加到公式链表
            if (!formula->clause_list) {
                formula->clause_list = clause;
            } else {
                last_clause->next = clause;
            }
            last_clause = clause;
            formula->num_clauses++;
        }
    }

    // 约束 2: 每个单元格至多有一个数字 (为每对不同的数字k1,k2添加子句 ~P_ijk1 V ~P_ijk2)
    for (int i = 0; i < SIZE; i++) {
        for (int j = 0; j < SIZE; j++) {
            for (int k1 = 1; k1 <= SIZE; k1++) {
                for (int k2 = k1 + 1; k2 <= SIZE; k2++) {
                    Clause* clause = create_empty_clause();
                    if (!clause) { goto error_cleanup; }
                    add_literal_to_clause(clause, -var_index(i, j, k1));
                    add_literal_to_clause(clause, -var_index(i, j, k2));
                    if (!formula->clause_list) {
                        formula->clause_list = clause;
                    } else {
                        last_clause->next = clause;
                    }
                    last_clause = clause;
                    formula->num_clauses++;
                }
            }
        }
    }

    // 约束 3: 行约束 - 每行每个数字恰好出现一次
    for (int i = 0; i < SIZE; i++) {
        for (int k = 1; k <= SIZE; k++) {
            // 3a: 至少出现一次 (子句: P_i1k V P_i2k V ... V P_i9k)
            Clause* clause = create_empty_clause();
            if (!clause) { goto error_cleanup; }
            for (int j = 0; j < SIZE; j++) {
                add_literal_to_clause(clause, var_index(i, j, k));
            }
            if (!formula->clause_list) {
                formula->clause_list = clause;
            } else {
                last_clause->next = clause;
            }
            last_clause = clause;
            formula->num_clauses++;

            // 3b: 至多出现一次 (为每对不同的列j1,j2添加子句 ~P_ij1k V ~P_ij2k)
            for (int j1 = 0; j1 < SIZE; j1++) {
                for (int j2 = j1 + 1; j2 < SIZE; j2++) {
                    Clause* clause2 = create_empty_clause();
                    if (!clause2) { goto error_cleanup; }
                    add_literal_to_clause(clause2, -var_index(i, j1, k));
                    add_literal_to_clause(clause2, -var_index(i, j2, k));
                    if (!formula->clause_list) {
                        formula->clause_list = clause2;
                    } else {
                        last_clause->next = clause2;
                    }
                    last_clause = clause2;
                    formula->num_clauses++;
                }
            }
        }
    }

    // 约束 4: 列约束 - 每列每个数字恰好出现一次 (与行约束类似)
    for (int j = 0; j < SIZE; j++) {
        for (int k = 1; k <= SIZE; k++) {
            // 4a: 至少出现一次
            Clause* clause = create_empty_clause();
            if (!clause) { goto error_cleanup; }
            for (int i = 0; i < SIZE; i++) {
                add_literal_to_clause(clause, var_index(i, j, k));
            }
            if (!formula->clause_list) {
                formula->clause_list = clause;
            } else {
                last_clause->next = clause;
            }
            last_clause = clause;
            formula->num_clauses++;

            // 4b: 至多出现一次
            for (int i1 = 0; i1 < SIZE; i1++) {
                for (int i2 = i1 + 1; i2 < SIZE; i2++) {
                    Clause* clause2 = create_empty_clause();
                    if (!clause2) { goto error_cleanup; }
                    add_literal_to_clause(clause2, -var_index(i1, j, k));
                    add_literal_to_clause(clause2, -var_index(i2, j, k));
                    if (!formula->clause_list) {
                        formula->clause_list = clause2;
                    } else {
                        last_clause->next = clause2;
                    }
                    last_clause = clause2;
                    formula->num_clauses++;
                }
            }
        }
    }

    // 约束 5: 宫约束 - 每个3x3宫每个数字恰好出现一次
    for (int box_row = 0; box_row < 3; box_row++) {
        for (int box_col = 0; box_col < 3; box_col++) {
            for (int k = 1; k <= SIZE; k++) {
                // 5a: 至少出现一次
                Clause* clause = create_empty_clause();
                if (!clause) { goto error_cleanup; }
                for (int i = 0; i < 3; i++) {
                    for (int j = 0; j < 3; j++) {
                        int row = box_row * 3 + i;
                        int col = box_col * 3 + j;
                        add_literal_to_clause(clause, var_index(row, col, k));
                    }
                }
                if (!formula->clause_list) {
                    formula->clause_list = clause;
                } else {
                    last_clause->next = clause;
                }
                last_clause = clause;
                formula->num_clauses++;

                // 5b: 至多出现一次 (为宫中每对不同的位置添加子句)
                // 注意：这里使用四重循环，但内层循环可以优化。这里确保每对格子只比较一次。
                for (int i1 = 0; i1 < 3; i1++) {
                    for (int j1 = 0; j1 < 3; j1++) {
                        int row1 = box_row * 3 + i1;
                        int col1 = box_col * 3 + j1;
                        for (int i2 = 0; i2 < 3; i2++) {
                            for (int j2 = 0; j2 < 3; j2++) {
                                if (i1 == i2 && j1 == j2) continue; // 跳过同一个格子
                                int row2 = box_row * 3 + i2;
                                int col2 = box_col * 3 + j2;
                                // 确保每对只添加一次子句（例如 (1,2) 和 (2,1) 是同一个子句）
                                // 简单的实现是每次都添加，但会导致重复子句。这里通过索引控制避免重复。
                                // 更高效的方法是使用组合数学，但为了清晰起见，这里使用简单判断。
                                // 假设格子按行主序排列，只有当 (row1, col1) 在 (row2, col2) 之前时才添加子句
                                // 这里使用一个简单的判断：如果 (row1*9+col1) < (row2*9+col2) 则添加
                                // 但实际上，由于宫中格子数量少，直接添加所有组合（除去自身）也是可以的，会有重复但逻辑正确。
                                // 这里选择直接添加，后续可优化。
                                Clause* clause2 = create_empty_clause();
                                if (!clause2) { goto error_cleanup; }
                                add_literal_to_clause(clause2, -var_index(row1, col1, k));
                                add_literal_to_clause(clause2, -var_index(row2, col2, k));
                                if (!formula->clause_list) {
                                    formula->clause_list = clause2;
                                } else {
                                    last_clause->next = clause2;
                                }
                                last_clause = clause2;
                                formula->num_clauses++;
                            }
                        }
                    }
                } // End of 5b loops
            }
        }
    }

    // --- 预设值约束 ---
    for (int i = 0; i < SIZE; i++) {
        for (int j = 0; j < SIZE; j++) {
            if (sudoku->grid[i][j] != 0) {
                Clause* clause = create_empty_clause();
                if (!clause) { goto error_cleanup; }
                // 添加单位子句，强制该格子为该数字
                add_literal_to_clause(clause, var_index(i, j, sudoku->grid[i][j]));
                if (!formula->clause_list) {
                    formula->clause_list = clause;
                } else {
                    last_clause->next = clause;
                }
                last_clause = clause;
                formula->num_clauses++;
            }
        }
    }

    // --- 百分号数独的额外区域约束 ---
    if (sudoku->type == PERCENT_SUDOKU) {
        // 只处理前4个定义好的区域（主对角线、副对角线、上窗、下窗）
        for (int region = 0; region < 4; region++) {
            for (int k = 1; k <= SIZE; k++) {
                // 额外约束 a: 区域中每个数字至少出现一次
                Clause* clause = create_empty_clause();
                if (!clause) { goto error_cleanup; }
                for (int i = 0; i < 9; i++) {
                    int pos = percent_regions[region][i];
                    int r = pos / SIZE;   // 计算行号
                    int c = pos % SIZE;   // 计算列号
                    add_literal_to_clause(clause, var_index(r, c, k));
                }
                if (!formula->clause_list) {
                    formula->clause_list = clause;
                } else {
                    last_clause->next = clause;
                }
                last_clause = clause;
                formula->num_clauses++;

                // 额外约束 b: 区域中每个数字至多出现一次 (为区域内每对不同的位置添加子句)
                for (int i = 0; i < 9; i++) {
                    for (int j = i + 1; j < 9; j++) {
                        Clause* clause2 = create_empty_clause();
                        if (!clause2) { goto error_cleanup; }
                        int pos1 = percent_regions[region][i];
                        int pos2 = percent_regions[region][j];
                        int r1 = pos1 / SIZE;
                        int c1 = pos1 % SIZE;
                        int r2 = pos2 / SIZE;
                        int c2 = pos2 % SIZE;
                        add_literal_to_clause(clause2, -var_index(r1, c1, k));
                        add_literal_to_clause(clause2, -var_index(r2, c2, k));
                        if (!formula->clause_list) {
                            formula->clause_list = clause2;
                        } else {
                            last_clause->next = clause2;
                        }
                        last_clause = clause2;
                        formula->num_clauses++;
                    }
                }
            }
        }
    }

    return formula; // 成功构建公式

error_cleanup:
    destroy_formula(formula);
    return NULL;
}

/**
 * @brief 生成百分号数独谜题（实现较为复杂，尝试回溯法，失败则使用DPLL）
 * @param sudoku 目标数独（将被填充生成的谜题）
 * @param clues 需要的提示数（已知格子数）
 * @return bool 生成成功返回 true，失败返回 false
 */
bool generate_percent_sudoku(Sudoku* sudoku, int clues) {
    int max_attempts = 1000;
    for (int attempt = 0; attempt < max_attempts; attempt++) {
        // 清空数独
        for (int i = 0; i < SIZE; i++) {
            for (int j = 0; j < SIZE; j++) {
                sudoku->grid[i][j] = 0;
            }
        }

        // 尝试生成完整的百分号数独终盘
        if (solve_sudoku(sudoku)) {
            // 检查生成的终盘是否满足百分号数独的额外约束（回溯法不强制这些约束）
            bool valid = true;
            // ... (检查主对角线、副对角线、上窗、下窗的数字唯一性) ...
            for (int k = 1; k <= SIZE && valid; k++) {
                int count = 0;
                for (int i = 0; i < SIZE; i++) {
                    if (sudoku->grid[i][i] == k) count++;
                }
                if (count > 1) valid = false;
            }
            // ... (类似检查其他区域) ...
            for (int k = 1; k <= SIZE && valid; k++) {
                int count = 0;
                for (int i = 0; i < SIZE; i++) {
                    if (sudoku->grid[i][SIZE-1-i] == k) count++;
                }
                if (count > 1) valid = false;
            }
            for (int k = 1; k <= SIZE && valid; k++) {
                int count = 0;
                for (int i = 1; i <= 3; i++) {
                    for (int j = 1; j <= 3; j++) {
                        if (sudoku->grid[i][j] == k) count++;
                    }
                }
                if (count > 1) valid = false;
            }
            for (int k = 1; k <= SIZE && valid; k++) {
                int count = 0;
                for (int i = 5; i <= 7; i++) {
                    for (int j = 5; j <= 7; j++) {
                        if (sudoku->grid[i][j] == k) count++;
                    }
                }
                if (count > 1) valid = false;
            }

            if (valid) {
                // 挖空：从完整终盘中移除数字，直到剩下clues个提示，并确保有唯一解
                int cells_to_remove = 81 - clues;
                int removed = 0;
                int attempts = 0;
                int max_remove_attempts = 200;

                Sudoku temp = *sudoku; // 创建副本用于挖空尝试

                while (removed < cells_to_remove && attempts < max_remove_attempts) {
                    int row = rand() % SIZE;
                    int col = rand() % SIZE;

                    if (temp.grid[row][col] != 0) {
                        int backup = temp.grid[row][col];
                        temp.grid[row][col] = 0;

                        // 检查挖空后是否仍有唯一解
                       if (has_unique_solution(&temp)) {
                            removed++;
                                sudoku->grid[row][col] = 0;
                        } else {
                            temp.grid[row][col] = backup; // 回溯，恢复数字
                        }
                    }
                    attempts++;
                }

                if (removed == cells_to_remove) {
                    return true; // 成功生成
                }
            } // End if valid
        } // End if solve_sudoku
    } // End for attempts

    // 回溯法失败，使用 DPLL 方法生成
    printf("回溯法生成失败，使用DPLL求解...\n");

    // 创建一个空的百分号数独（用于生成CNF约束）
    Sudoku empty_sudoku;
    empty_sudoku.type = PERCENT_SUDOKU;
    for (int i = 0; i < SIZE; i++) {
        for (int j = 0; j < SIZE; j++) {
            empty_sudoku.grid[i][j] = 0;
        }
    }

    CNFFormula* formula = sudoku_to_cnf_formula(&empty_sudoku);
    if (!formula) return false;

    SATResult* result = dpll_solve(formula);
    if (!result || !result->is_satisfiable) {
        destroy_formula(formula);
        if (result) destroy_sat_result(result);
        return false;
    }

    // 从DPLL的解中提取数独终盘
    for (int i = 0; i < SIZE; i++) {
        for (int j = 0; j < SIZE; j++) {
            for (int k = 1; k <= SIZE; k++) {
                int var = var_index(i, j, k);
                if (var <= formula->num_vars && result->assignment[var] == 1) {
                    sudoku->grid[i][j] = k;
                    break;
                }
            }
        }
    }

    // 挖空 (与上面回溯法中的挖空逻辑相同)
    int cells_to_remove = 81 - clues;
    int removed = 0;
    int attempts = 0;
    int max_remove_attempts = 200;

    Sudoku temp = *sudoku;

    while (removed < cells_to_remove && attempts < max_remove_attempts) {
        int row = rand() % SIZE;
        int col = rand() % SIZE;

        if (temp.grid[row][col] != 0) {
            int backup = temp.grid[row][col];
            temp.grid[row][col] = 0;

            Sudoku test = temp;
            if (solve_sudoku(&test)) {
                removed++;
                sudoku->grid[row][col] = 0;
            } else {
                temp.grid[row][col] = backup;
            }
        }
        attempts++;
    }

    destroy_formula(formula);
    destroy_sat_result(result);

    return removed == cells_to_remove;
}

/**
 * @brief 生成数独谜题
 * @param sudoku 目标数独
 * @param clues 提示数
 * @return bool 成功返回 true，失败返回 false
 */
bool generate_sudoku(Sudoku* sudoku, int clues) {
    if (!sudoku || clues < 17 || clues > 81) return false;

    // 清空数独
    for (int i = 0; i < SIZE; i++) {
        for (int j = 0; j < SIZE; j++) {
            sudoku->grid[i][j] = 0;
        }
    }

    if (sudoku->type == PERCENT_SUDOKU) {
        return generate_percent_sudoku(sudoku, clues);
    } else {
        // 普通数独：生成终盘，然后挖空
        if (!solve_sudoku(sudoku)) return false;

        int cells_to_remove = 81 - clues;
        int removed = 0;
        int attempts = 0;
        int max_attempts = 200;

        Sudoku temp = *sudoku;

        while (removed < cells_to_remove && attempts < max_attempts) {
            int row = rand() % SIZE;
            int col = rand() % SIZE;

            if (temp.grid[row][col] != 0) {
                int backup = temp.grid[row][col];
                temp.grid[row][col] = 0;

               if (has_unique_solution(&temp)) {
                removed++;
                sudoku->grid[row][col] = 0;
                } else {
                    temp.grid[row][col] = backup;
                }
            }
            attempts++;
        }

        return removed == cells_to_remove;
    }
}

/**
 * @brief 将数独输出为 CNF 文件
 * @param sudoku 数独
 * @param filename 文件名
 * @return bool 成功返回 true，失败返回 false
 */
bool sudoku_to_cnf(Sudoku* sudoku, const char* filename) {
    if (!sudoku || !filename) return false;

    CNFFormula* formula = sudoku_to_cnf_formula(sudoku);
    if (!formula) return false;

    FILE* file = fopen(filename, "w");
    if (!file) {
        destroy_formula(formula);
        return false;
    }

    // 写入 CNF 文件头
    fprintf(file, "p cnf %d %d\n", formula->num_vars, formula->num_clauses);

    // 写入所有子句
    Clause* current_clause = formula->clause_list;
    while (current_clause) {
        ClauseNode* current_lit = current_clause->head;
        while (current_lit) {
            fprintf(file, "%d ", current_lit->lit);
            current_lit = current_lit->next;
        }
        fprintf(file, "0\n"); // 子句以0结束
        current_clause = current_clause->next;
    }

    fclose(file);
    destroy_formula(formula);
    return true;
}

/**
 * @brief 从 CNF 文件（数独问题）中解析出解，并转换为数独结构
 * @param filename CNF 文件路径
 * @param type 数独类型
 * @return Sudoku* 指向解的数独的指针，失败返回 NULL
 */
Sudoku* cnf_to_sudoku(const char* filename, SudokuType type) {
    if (!filename) return NULL;

    CNFFormula* formula = parse_cnf_file(filename);
    if (!formula) return NULL;

    SATResult* result = dpll_solve(formula);
    if (!result || !result->is_satisfiable) {
        destroy_formula(formula);
        if (result) destroy_sat_result(result);
        return NULL;
    }

    Sudoku* sudoku = create_empty_sudoku(type);
    if (!sudoku) {
        destroy_formula(formula);
        destroy_sat_result(result);
        return NULL;
    }

    // 从SAT结果的赋值中提取数独的解
    for (int i = 0; i < SIZE; i++) {
        for (int j = 0; j < SIZE; j++) {
            for (int k = 1; k <= SIZE; k++) {
                int var = var_index(i, j, k);
                // 确保变量编号在范围内，且该变量被赋值为真
                if (var <= formula->num_vars && result->assignment[var] == 1) {
                    sudoku->grid[i][j] = k;
                    break; // 一个格子只对应一个为真的变量
                }
            }
        }
    }

    destroy_formula(formula);
    destroy_sat_result(result);
    return sudoku;
}