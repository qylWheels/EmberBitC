#ifndef _EMBERBIT_PARSER_H_
#define _EMBERBIT_PARSER_H_

#include "lexer.h"
#include "objpool.h"
#include "strpool.h"
#include "types.h"

#include <stdint.h>

enum expr_kind {
    EXPR_NIL,
    EXPR_INT_LIT,
    EXPR_ID,
    EXPR_ARRAY,
    EXPR_PREFIX,
    EXPR_INFIX,
    EXPR_SUFFIX,
    EXPR_FUNC,
    EXPR_CALL,
    EXPR_CLASS,
    EXPR_GET_MEMBER,
    EXPR_GET_STATIC_METHOD,
};
enum prefix_op {
    PREFIX_OP_NOT,
    PREFIX_OP_MINUS,
};
enum infix_op {
    /* Arithmetic operators */
    INFIX_OP_ADD,
    INFIX_OP_SUB,
    INFIX_OP_MUL,
    INFIX_OP_DIV,

    /* Comparison operators */
    INFIX_OP_LESS,
    INFIX_OP_LESS_EQUAL,
    INFIX_OP_EQUAL,
    INFIX_OP_GREATER,
    INFIX_OP_GREATER_EQUAL,
    INFIX_OP_NOT_EQUAL,

    /* Logical operators */
    INFIX_OP_OR,
    INFIX_OP_AND,

    /* Access operators */
    INFIX_OP_GET_MEMBER,
    INFIX_OP_GET_MEMBER_OF_PTR,
    INFIX_OP_GET_STATIC_METHOD,
};
enum suffix_op {
    SUFFIX_OP_INDEX,
    SUFFIX_OP_CALL,
};
struct class_field;
struct expr {
    enum expr_kind kind;
    union {
        int64_t i;
        const char *id;
        struct expr *arr_elems;
        struct {
            const char **params;
            struct stmt *stmts;
        } func;
        struct {
            const char *key;
            struct expr *value;
        } *class_fields; /* Hashmap. */
        struct {
            enum prefix_op op;
            struct expr *e;
        } prefix;
        struct {
            enum infix_op op;
            struct expr *lhs, *rhs;
        } infix;
        struct {
            enum suffix_op op;
            struct expr *e;
            union {
                struct expr *index;
                struct expr *args;
            } u;
        } suffix;
    } u;
};
struct class_field {
    const char *id;
    struct expr e;
};

enum stmt_kind {
    STMT_ASSIGN,
    STMT_EXPR,
    STMT_PRINT,
    STMT_RETURN,
    STMT_WHILE,
    STMT_IF,
    STMT_GC,
};
enum assign_stmt_lvalue_type {
    ASSIGN_STMT_LVALUE_ID,
    ASSIGN_STMT_LVALUE_INDEX,
    ASSIGN_STMT_LVALUE_MEMBER,
};
struct stmt_elif {
    struct expr guard;
    struct stmt *body;
};
struct stmt {
    enum stmt_kind kind;
    union {
        struct {
            enum assign_stmt_lvalue_type lvalue_type;
            struct expr lhs_base;
            union {
                struct expr index;
                const char *field_id;
            } u;
            struct expr e;
        } assign;
        struct {
            struct expr e;
        } expr;
        struct {
            struct expr e;
        } print;
        struct expr ret;
        struct {
            struct expr guard;
            struct stmt *body;
        } while_;
        struct {
            struct expr guard;
            struct stmt *then_body;
            struct stmt_elif *elifs;
            struct stmt *else_body;
        } if_;
    } u;
};

struct func_decl {
    const char *id;
    struct {
        const char *id;
        struct type type;
    } *params;
};

enum top_def_type {
    TOP_DEF_IMPORT,
    TOP_DEF_FUNC,
    TOP_DEF_INTERFACE,
    TOP_DEF_STMT,
};
struct top_def {
    enum top_def_type type;
    union {
        struct {
            struct {
                const char *part;
            } *parts;
        } import;
        struct {
            struct func_decl decl;
            struct stmt *stmts;
        } func_def;
        struct {
            const char *id;
            struct func_decl *func_decls;
        } interface_def;
        struct stmt stmt;
    } u;
};

enum parser_error_kind {
    PARSER_ERR_OK,
    PARSER_ERR_LEX,
    PARSER_ERR_SYNTAX,
};
struct parser_error {
    enum parser_error_kind kind;
    uint64_t line, col;
    union {
        struct lexer_error lerr;
        const char *msg;
    } u;
};
struct _parser_binding_power {
    int32_t lbp; /* Left binding power. */
    int32_t rbp; /* Right binding power. */
};
struct parser {
    struct lexer *lexer;
    struct strpool strpool;
    struct objpool exprpool;
    struct {
        enum token_type key;                /* Operator. */
        struct _parser_binding_power value; /* Binding power. */
    } *bp_map;                              /* Binding power map. */
};

/* Error reporting. */
void parser_print_error_msg(struct parser_error *err);

struct parser_error parser_init(struct parser *p, struct lexer *lexer);
struct parser_error parser_deinit(struct parser *p);
/* *top_defs must be NULL and we will use stb_array to store the parsed top
 * definitions in it. */
struct parser_error parser_parse(struct parser *p, struct top_def **top_defs);

#endif /* _EMBERBIT_PARSER_H_ */
