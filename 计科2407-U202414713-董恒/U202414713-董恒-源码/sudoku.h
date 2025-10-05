#ifndef SUDOKU_H // 防止头文件被重复包含
#define SUDOKU_H

#include <stdbool.h>

#define SIZE 9 // 数独大小 9x9
#define PERCENT_SIZE 12 // 百分号数独区域数组的大小

// 数独类型枚举
typedef enum {
    NORMAL_SUDOKU,   // 普通数独
    PERCENT_SUDOKU   // 百分号数独（有额外约束）
} SudokuType;

// 数独结构体
typedef struct {
    int grid[SIZE][SIZE]; // 9x9 的格子，0表示空
    SudokuType type;      // 数独类型
} Sudoku;

// 声明外部常量，表示百分号数独的额外区域定义（在sudoku.cpp中定义）
extern const int percent_regions[PERCENT_SIZE][9];

// 函数声明

// 创建空数独
Sudoku* create_empty_sudoku(SudokuType type);
// 销毁数独
void destroy_sudoku(Sudoku* sudoku);
// 计算数独变量编号
int var_index(int row, int col, int num);
// 检查数字放置是否有效
bool is_valid_placement(Sudoku* sudoku, int row, int col, int num);
// 求解数独
bool solve_sudoku(Sudoku* sudoku);
// 打印数独
void print_sudoku(Sudoku* sudoku);
// 生成数独谜题
bool generate_sudoku(Sudoku* sudoku, int clues);
// 将数独输出为CNF文件
bool sudoku_to_cnf(Sudoku* sudoku, const char* filename);
// 从CNF文件解析出数独解
Sudoku* cnf_to_sudoku(const char* filename, SudokuType type);
//检查数独是否有唯一解
bool has_unique_solution(Sudoku* sudoku);

#endif // 结束 #ifndef SUDOKU_H