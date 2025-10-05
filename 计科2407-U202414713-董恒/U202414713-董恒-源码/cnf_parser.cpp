#include "cnf_parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief 创建一个新的空子句 (Clause 结构体)
 * @return Clause* 指向新创建的子句的指针，如果内存分配失败则返回 NULL
 */
Clause* create_empty_clause() {
    Clause* clause = (Clause*)malloc(sizeof(Clause));
    if (!clause) return NULL; // 检查内存分配是否成功
    clause->head = NULL;      // 子句的文字链表头指针初始化为空
    clause->size = 0;         // 子句的大小（文字数量）初始化为 0
    clause->next = NULL;      // 指向公式中下一个子句的指针初始化为空
    return clause;
}

/**
 * @brief 向一个子句中添加一个文字
 * @param clause 目标子句的指针
 * @param lit 要添加的文字（整数，正数表示正文字，负数表示负文字）
 * @return bool 添加成功返回 true，失败（内存分配失败）返回 false
 */
bool add_literal_to_clause(Clause* clause, Literal lit) {
    ClauseNode* new_node = (ClauseNode*)malloc(sizeof(ClauseNode)); // 分配新节点内存
    if (!new_node) return false; // 检查内存分配是否成功
    new_node->lit = lit;         // 设置新节点的文字值
    new_node->next = clause->head; // 将新节点插入到链表头部
    clause->head = new_node;     // 更新子句的头指针指向新节点
    clause->size++;              // 增加子句的大小计数
    return true;
}

/**
 * @brief 销毁一个子句，释放其占用的所有内存
 * @param clause 要销毁的子句的指针
 */
void destroy_clause(Clause* clause) {
    if (!clause) return; // 如果指针为空，直接返回
    ClauseNode* current = clause->head;
    // 循环释放子句中所有文字节点 (ClauseNode) 的内存
    while (current) {
        ClauseNode* next = current->next; // 保存下一个节点的指针
        free(current);                    // 释放当前节点
        current = next;                   // 移动到下一个节点
    }
    free(clause); // 最后释放子句结构体本身的内存
}

/**
 * @brief 解析指定的 CNF 文件，构建 CNF 公式的内存表示
 * @param filepath CNF 文件的路径
 * @return CNFFormula* 指向解析后公式的指针，如果解析失败则返回 NULL
 */
CNFFormula* parse_cnf_file(const char* filepath) {
    FILE* file = fopen(filepath, "r"); // 以只读方式打开文件
    if (!file) {
        perror("Error opening CNF file"); // 输出错误信息
        return NULL;
    }

    CNFFormula* formula = (CNFFormula*)malloc(sizeof(CNFFormula)); // 分配公式内存
    if (!formula) {
        fclose(file); // 内存分配失败，关闭文件后返回
        return NULL;
    }
    // 初始化公式结构体字段
    formula->num_vars = 0;
    formula->num_clauses = 0;
    formula->clause_list = NULL;

    char line[4096];  // 行缓冲区
    Clause* last_clause = NULL; // 用于跟踪公式链表中最后一个子句，便于追加新子句

    // 逐行读取文件
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == 'c' || line[0] == 'C') {
            // 忽略注释行 (以 'c' 或 'C' 开头)
            continue;
        } else if (line[0] == 'p' || line[0] == 'P') {
            // 解析问题行 (以 'p' 或 'P' 开头)，格式应为 "p cnf <变量数> <子句数>"
            if (sscanf(line, "p cnf %d %d", &formula->num_vars, &formula->num_clauses) != 2) {
                fprintf(stderr, "Error: Invalid problem line format.\n");
                destroy_formula(formula); // 解析失败，清理已分配的内存
                fclose(file);
                return NULL;
            }
        } else {
            // 处理子句行
            Clause* new_clause = create_empty_clause(); // 为新的子句分配内存
            if (!new_clause) {
                destroy_formula(formula); // 内存分配失败，清理已分配的内存
                fclose(file);
                return NULL;
            }

            // 使用 strtok 分割行中的 token（文字），分隔符为空格、制表符、换行符
            char* token = strtok(line, " \t\n");
            while (token != NULL) {
                int lit_val = atoi(token); // 将 token 转换为整数
                if (lit_val == 0) break;   // 遇到 0 表示子句结束
                // 将文字添加到当前子句中
                if (!add_literal_to_clause(new_clause, lit_val)) {
                    // 添加失败，清理内存后返回
                    destroy_clause(new_clause);
                    destroy_formula(formula);
                    fclose(file);
                    return NULL;
                }
                token = strtok(NULL, " \t\n"); // 获取下一个 token
            }

            // 将新子句添加到公式的子句链表中
            if (formula->clause_list == NULL) {
                formula->clause_list = new_clause; // 链表为空，新子句作为头节点
            } else {
                last_clause->next = new_clause; // 链表不为空，追加到末尾
            }
            last_clause = new_clause; // 更新最后一个子句的指针
        }
    }

    fclose(file); // 关闭文件
    return formula; // 返回解析成功的公式
}

/**
 * @brief 销毁整个 CNF 公式，释放所有相关内存
 * @param formula 要销毁的公式的指针
 */
void destroy_formula(CNFFormula* formula) {
    if (!formula) return; // 如果指针为空，直接返回
    Clause* current = formula->clause_list;
    // 循环释放公式中所有子句的内存
    while (current) {
        Clause* next = current->next; // 保存下一个子句的指针
        destroy_clause(current);      // 销毁当前子句
        current = next;               // 移动到下一个子句
    }
    free(formula); // 最后释放公式结构体本身的内存
}

/**
 * @brief 验证并打印 CNF 公式的内容，用于调试
 * @param formula 要验证和打印的公式的指针
 */
void verify_and_print_formula(CNFFormula* formula) {
    if (!formula) {
        printf("Formula is NULL.\n");
        return;
    }

    printf("CNF Formula Verification:\n");
    printf("Variables: %d, Clauses: %d\n", formula->num_vars, formula->num_clauses);

    Clause* current_clause = formula->clause_list;
    int clause_index = 1;
    // 遍历所有子句
    while (current_clause) {
        printf("Clause %d: ", clause_index++);
        ClauseNode* current_lit = current_clause->head;
        // 遍历当前子句的所有文字
        while (current_lit) {
            printf("%d ", current_lit->lit); // 打印文字
            current_lit = current_lit->next;
        }
        printf("0\n"); // 每个子句以 0 结尾（标准 CNF 格式）
        current_clause = current_clause->next;
    }
}