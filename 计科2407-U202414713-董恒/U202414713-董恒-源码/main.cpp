#include "cnf_parser.h"
#include "dpll_solver.h"
#include "sudoku.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/**
 * @brief 打印程序的使用说明
 * @param program_name 程序名称（通常是 argv[0]）
 */
void print_usage(const char* program_name) {
    printf("用法:\n");
    printf("  %s solve <cnf文件>                     - 求解CNF文件\n", program_name);
    printf("  %s sudoku_game <类型>                  - 进入数独游戏模式\n", program_name);
    printf("类型: 1(普通数独), 2(百分号数独)\n");
    printf("  %s solve_sudoku_cnf <cnf文件> <类型>   - 从CNF文件解数独\n", program_name);
    printf("类型: 1(普通数独), 2(百分号数独)\n");
    printf("\n或者直接运行程序进入交互模式\n");
}

/**
 * @brief 将 SAT 求解结果保存到 .res 文件中
 * @param filename 要保存的文件名
 * @param is_satisfiable 公式是否可满足
 * @param assignment 赋值数组（如果可满足）
 * @param num_vars 变量总数
 * @param solve_time_ms 求解时间（毫秒）
 * @return bool 保存成功返回 true，失败返回 false
 */
bool save_result_to_res(const char* filename, bool is_satisfiable, int* assignment, int num_vars, double solve_time_ms) {
    FILE* file = fopen(filename, "w");
    if (!file) {
        printf("错误: 无法创建RES文件 %s\n", filename);
        return false;
    }
    if (is_satisfiable) {
        fprintf(file, "s 1\n"); // s 行：1 表示可满足
        fprintf(file, "v ");    // v 行：列出赋值
        for (int i = 1; i <= num_vars; i++) {
            if (assignment[i] == 1) {
                fprintf(file, "%d ", i); // 变量为真，输出正数
            } else {
                fprintf(file, "-%d ", i); // 变量为假，输出负数
            }
        }
        fprintf(file, "\n");
    } else {
        fprintf(file, "s 0\n"); // s 行：0 表示不可满足
    }
    fprintf(file, "t %.0f\n", solve_time_ms); // t 行：记录求解时间（取整）
    fclose(file);
    printf("结果已保存到: %s\n", filename);
    return true;
}

/**
 * @brief 根据 CNF 文件名生成对应的 RES 文件名（替换扩展名）
 * @param cnf_filename CNF 文件名
 * @param res_filename 生成的 RES 文件名（输出参数）
 * @param res_filename_size res_filename 缓冲区的大小
 */
void generate_res_filename(const char* cnf_filename, char* res_filename, size_t res_filename_size) {
    const char* last_dot = strrchr(cnf_filename, '.');
    if (last_dot && strcmp(last_dot, ".cnf") == 0) {
        // 如果原文件有 .cnf 扩展名，则替换为 .res
        size_t prefix_len = last_dot - cnf_filename;
        if (prefix_len < res_filename_size - 5) { // 确保缓冲区足够大（前缀长度 + .res\0）
            strncpy(res_filename, cnf_filename, prefix_len);
            strcpy(res_filename + prefix_len, ".res");
        } else {
            snprintf(res_filename, res_filename_size, "result.res"); // 缓冲区太小，使用默认名
        }
    } else {
        // 原文件没有 .cnf 扩展名，直接追加 .res
        snprintf(res_filename, res_filename_size, "%s.res", cnf_filename);
    }
}

/**
 * @brief 数独游戏模式的主函数
 * @param type 数独类型（普通或百分号）
 */
void sudoku_game_mode(SudokuType type) {
    printf("=== 数独游戏 ===\n");
    printf("类型: %s\n", type == NORMAL_SUDOKU ? "普通数独" : "百分号数独");

    // 创建空数独
    Sudoku* sudoku = create_empty_sudoku(type);
    if (!sudoku) {
        printf("错误: 无法创建数独\n");
        return;
    }

    // 获取用户想要的提示数（已知格子数）
    int clues;
    printf("请输入提示数 (17-81): ");
    if (scanf("%d", &clues) != 1 || clues < 17 || clues > 81) {
        printf("错误: 提示数必须在17-81之间\n");
        destroy_sudoku(sudoku);
        return;
    }

    // 生成数独谜题
    printf("正在生成数独...\n");
    srand((unsigned int)time(NULL)); // 初始化随机种子
    if (!generate_sudoku(sudoku, clues)) {
        printf("错误: 数独生成失败\n");
        destroy_sudoku(sudoku);
        return;
    }

    printf("数独生成成功!\n");
    print_sudoku(sudoku);

    // 提供保存 CNF 文件的选项
    char save_cnf;
    printf("是否保存为CNF文件? (y/n): ");
    scanf(" %c", &save_cnf); // 注意空格，消耗之前的换行符
    if (save_cnf == 'y' || save_cnf == 'Y') {
        char filename[256];
        printf("请输入文件名: ");
        scanf("%s", filename);
        if (sudoku_to_cnf(sudoku, filename)) {
            printf("CNF文件已保存到: %s\n", filename);
        } else {
            printf("错误: 无法保存CNF文件\n");
        }
    }

    // 游戏主循环：提供自动求解和手动填写选项
    while (true) {
        printf("\n请选择操作:\n");
        printf("1. 自动求解\n");
        printf("2. 手动填写\n");
        printf("3. 返回主菜单\n");
        printf("请输入选择 (1-3): ");

        int choice;
        if (scanf("%d", &choice) != 1) {
            printf("输入错误，请重新输入\n");
            while (getchar() != '\n'); // 清空输入缓冲区
            continue;
        }

        if (choice == 1) {
            // 自动求解：生成临时 CNF 文件，调用求解器，显示结果
            char cnf_filename[256] = "temp_sudoku.cnf";
            if (sudoku_to_cnf(sudoku, cnf_filename)) {
                Sudoku* solved = cnf_to_sudoku(cnf_filename, type);
                if (solved) {
                    printf("数独有解!\n");
                    print_sudoku(solved);
                    destroy_sudoku(solved);
                } else {
                    printf("数独无解!\n");
                }
                remove(cnf_filename); // 删除临时文件
            } else {
                printf("错误: 无法创建临时CNF文件\n");
            }
        } else if (choice == 2) {
            // 手动填写模式
            Sudoku* play_sudoku = create_empty_sudoku(type);
            if (!play_sudoku) {
                printf("错误: 无法创建数独副本\n");
                continue;
            }

            // 复制初始数独状态到游戏副本
            for (int i = 0; i < SIZE; i++) {
                for (int j = 0; j < SIZE; j++) {
                    play_sudoku->grid[i][j] = sudoku->grid[i][j];
                }
            }

            // 手动填写循环
            while (true) {
                print_sudoku(play_sudoku);

                printf("请输入操作:\n");
                printf("1. 填写数字\n");
                printf("2. 检查解答\n");
                printf("3. 返回上一级\n");
                printf("请输入选择 (1-3): ");

                int play_choice;
                if (scanf("%d", &play_choice) != 1) {
                    printf("输入错误，请重新输入\n");
                    while (getchar() != '\n');
                    continue;
                }

                if (play_choice == 1) {
                    // 处理用户输入的数字
                    int row, col, num;
                    printf("请输入行号 (1-9): ");
                    if (scanf("%d", &row) != 1 || row < 1 || row > 9) {
                        printf("错误: 行号无效\n");
                        continue;
                    }
                    printf("请输入列号 (1-9): ");
                    if (scanf("%d", &col) != 1 || col < 1 || col > 9) {
                        printf("错误: 列号无效\n");
                        continue;
                    }
                    printf("请输入数字 (1-9): ");
                    if (scanf("%d", &num) != 1 || num < 1 || num > 9) {
                        printf("错误: 数字无效\n");
                        continue;
                    }

                    // 转换为 0-based 索引
                    row--;
                    col--;

                    // 检查是否是预设的格子（不可修改）
                    if (sudoku->grid[row][col] != 0) {
                        printf("错误: 此位置已有预设数字，不能修改\n");
                        continue;
                    }

                    // 检查数字在当前位置是否有效（符合数独规则）
                    if (is_valid_placement(play_sudoku, row, col, num)) {
                        play_sudoku->grid[row][col] = num;
                        printf("数字已填入\n");
                    } else {
                        printf("错误: 数字 %d 在此位置无效\n", num);
                    }
                } else if (play_choice == 2) {
                    // 检查用户完成的数独是否正确
                    bool complete = true;
                    bool correct = true;

                    for (int i = 0; i < SIZE && correct; i++) {
                        for (int j = 0; j < SIZE && correct; j++) {
                            if (play_sudoku->grid[i][j] == 0) {
                                complete = false; // 存在空白格，未完成
                                correct = false;
                                break;
                            }

                            // 检查当前数字放置是否有效：临时移除，检查规则，再放回
                            int num = play_sudoku->grid[i][j];
                            play_sudoku->grid[i][j] = 0;
                            if (!is_valid_placement(play_sudoku, i, j, num)) {
                                correct = false; // 数字无效
                            }
                            play_sudoku->grid[i][j] = num;
                        }
                    }

                    if (!complete) {
                        printf("数独尚未完成，请继续填写\n");
                    } else if (correct) {
                        printf("恭喜! 数独解答正确!\n");
                        print_sudoku(play_sudoku);
                        break; // 跳出手动填写循环
                    } else {
                        printf("解答错误，请检查并修改\n");
                    }
                } else if (play_choice == 3) {
                    break; // 跳出手动填写循环，返回游戏主菜单
                } else {
                    printf("无效选择，请重新输入\n");
                }
            } // End of manual play loop

            destroy_sudoku(play_sudoku);
        } else if (choice == 3) {
            break; // 跳出游戏主循环，返回程序主菜单
        } else {
            printf("无效选择，请重新输入\n");
        }
    } // End of game main loop

    destroy_sudoku(sudoku);
}

/**
 * @brief 程序的交互式主模式（菜单驱动）
 */
void interactive_mode() {
    printf("=== SAT求解器 ===\n");
    while (1) {
        printf("\n请选择操作:\n");
        printf("1. 求解CNF文件\n");
        printf("2. 数独游戏\n");
        printf("3. 从CNF文件解数独\n");
        printf("4. 退出\n");
        printf("请输入选择 (1-4): ");
        int choice;
        if (scanf("%d", &choice) != 1) {
            printf("输入错误，请重新输入\n");
            while (getchar() != '\n'); // 清空输入缓冲区
            continue;
        }
        if (choice == 1) {
            // 选项1：求解CNF文件
            char filename[256];
            printf("请输入CNF文件路径: ");
            scanf("%s", filename);
            CNFFormula* formula = parse_cnf_file(filename);
            if (!formula) {
                printf("错误: 无法解析CNF文件 %s\n", filename);
                continue;
            }
            printf("CNF文件内容:\n");
            verify_and_print_formula(formula);
            printf("\n");
            printf("正在求解...\n");
            clock_t start = clock();
            SATResult* result = dpll_solve(formula); // 调用DPLL求解器
            clock_t end = clock();
            double time_ms = ((double)(end - start) / CLOCKS_PER_SEC) * 1000; // 计算耗时
            if (result) {
                if (result->is_satisfiable) {
                    printf("SAT (求解时间: %.2f ms)\n", time_ms);
                    printf("解: ");
                    // 打印满足的变量（只打印为真的变量，假变量用负号表示，通常标准输出只打印真变量或全部变量）
                    for (int i = 1; i <= formula->num_vars; i++) {
                        if (result->assignment[i] == 1) {
                            printf("%d ", i);
                        } else if (result->assignment[i] == 0) {
                            printf("-%d ", i); // 这里选择打印所有变量的赋值
                        }
                    }
                    printf("0\n"); // 以0结尾（标准DIMACS格式）
                } else {
                    printf("UNSAT (求解时间: %.2f ms)\n", time_ms);
                }
                // 保存结果到 .res 文件
                char res_filename[256];
                generate_res_filename(filename, res_filename, sizeof(res_filename));
                save_result_to_res(res_filename, result->is_satisfiable, result->assignment, formula->num_vars, time_ms);
                destroy_sat_result(result); // 释放结果内存
            } else {
                printf("错误: 求解失败\n");
            }
            destroy_formula(formula); // 释放公式内存
        } else if (choice == 2) {
            // 选项2：进入数独游戏模式
            int type_choice;
            printf("请选择数独类型 (1.普通数独 2.百分号数独): ");
            if (scanf("%d", &type_choice) != 1) {
                printf("输入错误，请重新输入\n");
                while (getchar() != '\n');
                continue;
            }
            SudokuType type = (type_choice == 2) ? PERCENT_SUDOKU : NORMAL_SUDOKU;
            sudoku_game_mode(type); // 调用数独游戏函数
        } else if (choice == 3) {
            // 选项3：从CNF文件解数独（不进入游戏，直接求解并显示）
            int type_choice;
            printf("请选择数独类型 (1.普通数独 2.百分号数独): ");
            if (scanf("%d", &type_choice) != 1) {
                printf("输入错误，请重新输入\n");
                while (getchar() != '\n');
                continue;
            }
            SudokuType type = (type_choice == 2) ? PERCENT_SUDOKU : NORMAL_SUDOKU;
            char filename[256];
            printf("请输入CNF文件路径: ");
            scanf("%s", filename);
            Sudoku* sudoku = cnf_to_sudoku(filename, type); // 调用CNF转数独函数（内部会求解）
            if (sudoku) {
                printf("数独解:\n");
                print_sudoku(sudoku);
                destroy_sudoku(sudoku);
            } else {
                printf("错误: 无法从CNF文件解数独\n");
            }
        } else if (choice == 4) {
            printf("再见!\n");
            break; // 退出程序
        } else {
            printf("无效选择，请重新输入\n");
        }
    }
}

/**
 * @brief 程序主入口
 * @param argc 命令行参数个数
 * @param argv 命令行参数数组
 * @return int 程序退出码
 */
int main(int argc, char* argv[]) {
    // 如果没有命令行参数，进入交互模式
    if (argc < 2) {
        interactive_mode();
        return 0;
    }

    // 处理命令行参数
    if (strcmp(argv[1], "solve") == 0) {
        // 命令: solve <cnf文件>
        if (argc != 3) {
            printf("错误: solve命令需要CNF文件参数\n");
            print_usage(argv[0]);
            return 1;
        }
        CNFFormula* formula = parse_cnf_file(argv[2]);
        if (!formula) {
            printf("错误: 无法解析CNF文件 %s\n", argv[2]);
            return 1;
        }
        printf("CNF文件内容:\n");
        verify_and_print_formula(formula);
        printf("\n");
        printf("正在求解 %s...\n", argv[2]);
        clock_t start = clock();
        SATResult* result = dpll_solve(formula);
        clock_t end = clock();
        double time_ms = ((double)(end - start) / CLOCKS_PER_SEC) * 1000;
        if (result) {
            // ... (输出和保存结果的逻辑与交互模式中的选项1类似) ...
            if (result->is_satisfiable) {
                printf("SAT\n");
                printf("求解时间: %.2f ms\n", time_ms);
                printf("解: ");
                for (int i = 1; i <= formula->num_vars; i++) {
                    if (result->assignment[i] == 1) {
                        printf("%d ", i);
                    } else if (result->assignment[i] == 0) {
                        printf("-%d ", i);
                    }
                }
                printf("0\n");
            } else {
                printf("UNSAT\n");
                printf("求解时间: %.2f ms\n", time_ms);
            }
            char res_filename[256];
            generate_res_filename(argv[2], res_filename, sizeof(res_filename));
            save_result_to_res(res_filename, result->is_satisfiable, result->assignment, formula->num_vars, time_ms);
            destroy_sat_result(result);
        } else {
            printf("错误: 求解失败\n");
            // 即使求解失败（如内存不足），也尝试创建一个表示错误的结果文件
            char res_filename[256];
            generate_res_filename(argv[2], res_filename, sizeof(res_filename));
            FILE* file = fopen(res_filename, "w");
            if (file) {
                fprintf(file, "s -1\n"); // s -1 通常表示未知或错误
                fprintf(file, "t %.0f\n", time_ms);
                fclose(file);
                printf("结果已保存到: %s\n", res_filename);
            }
        }
        destroy_formula(formula);
    } else if (strcmp(argv[1], "sudoku_game") == 0) {
        // 命令: sudoku_game <类型>
        if (argc != 3) {
            printf("错误: sudoku_game命令需要类型参数\n");
            print_usage(argv[0]);
            return 1;
        }
        SudokuType type;
        if (strcmp(argv[2], "2") == 0) {
            type = PERCENT_SUDOKU;
        } else {
            type = NORMAL_SUDOKU;
        }
        sudoku_game_mode(type);
    } else if (strcmp(argv[1], "solve_sudoku_cnf") == 0) {
        // 命令: solve_sudoku_cnf <cnf文件> <类型>
        if (argc != 4) {
            printf("错误: solve_sudoku_cnf命令需要CNF文件参数和类型参数\n");
            print_usage(argv[0]);
            return 1;
        }
        SudokuType type;
        if (strcmp(argv[3], "2") == 0) {
            type = PERCENT_SUDOKU;
        } else {
            type = NORMAL_SUDOKU;
        }
        Sudoku* sudoku = cnf_to_sudoku(argv[2], type);
        if (sudoku) {
            printf("数独解:\n");
            print_sudoku(sudoku);
            destroy_sudoku(sudoku);
        } else {
            printf("错误: 无法从CNF文件解数独\n");
            return 1;
        }
    } else {
        // 无法识别的命令
        print_usage(argv[0]);
        return 1;
    }
    return 0;
}