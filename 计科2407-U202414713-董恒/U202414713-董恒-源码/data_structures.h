#ifndef DATA_STRUCTURES_H // 防止头文件被重复包含
#define DATA_STRUCTURES_H

#include <stdbool.h> // 引入布尔类型

// 定义文字 (Literal) 类型
// 使用整数表示，正数为正文字，负数为负文字
// 例如：5 表示变量 5 为正，-5 表示变量 5 为负
typedef int Literal;

// 定义子句节点 (ClauseNode) - 用于构建子句内的文字链表
typedef struct ClauseNode {
    Literal lit;             // 存储文字值
    struct ClauseNode* next; // 指向下一个文字节点的指针
} ClauseNode;

// 定义子句 (Clause) 结构 - 使用链表存储文字
typedef struct Clause {
    ClauseNode* head; // 指向子句文字链表头部的指针
    int size;         // 子句中包含的文字数量
    struct Clause* next; // 指向公式中下一个子句的指针
} Clause;

// 定义 CNF 公式 (CNFFormula) 结构 - 使用链表存储子句
typedef struct CNFFormula {
    int num_vars;    // 公式中变量的总数
    int num_clauses; // 公式中子句的总数
    Clause* clause_list; // 指向子句链表头部的指针
} CNFFormula;

// 定义 SAT 求解结果结构
typedef struct SATResult {
    bool is_satisfiable; // 公式是否可满足 (true=可满足, false=不可满足)
    int* assignment;     // 变量的赋值数组（如果可满足）。数组索引对应变量编号，值表示赋值 (1=真, 0=假)。通常 assignment[0] 不使用，变量从 1 开始。
    long long solve_time_ms; // 求解所花费的时间（毫秒）
} SATResult;

#endif // 结束 #ifndef DATA_STRUCTURES_H