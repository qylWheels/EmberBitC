#ifndef _EMBERBIT_PARSER_H_
#define _EMBERBIT_PARSER_H_

#include "lexer.h"
#include "types.h"

#include <stdint.h>

enum expr_kind {
    EXPR_INT_LIT,
    EXPR_ID,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_CALL,
    EXPR_GET_MEMBER,
    EXPR_GET_MEMBER_OF_PTR,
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

    /* Access operators */
    INFIX_OP_GET_MEMBER,
    INFIX_OP_GET_MEMBER_OF_PTR,
    INFIX_OP_GET_STATIC_METHOD,
};
enum suffix_op {
    SUFFIX_OP_CALL,
};
struct expr {
    enum expr_kind kind;
    union {
        int64_t i;
        struct {
            const char *start, *end;
        } id;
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
        } suffix;
    } u;
};

enum stmt_kind {
    STMT_CONST_DEF,
    STMT_VAR_DEF,
    STMT_ASSIGN,
    STMT_RETURN,
    STMT_IF,
    STMT_WHILE,
    STMT_EXPR,
};
struct stmt {
    enum stmt_kind kind;
    union {
        struct {
            const char *id_start, *id_end;
            struct type *type; /* Nullable. */
            struct expr e;
        } const_def;
        struct {
            const char *id_start, *id_end;
            struct type *type; /* Nullable. */
            struct expr e;
        } var_def;
        struct {
            const char *id_start, *id_end;
            struct expr e;
        } assign;
        struct {
            struct expr e;
        } return_;
        struct {
            struct expr guard;
            struct stmt *then_stmts;
            struct stmt *else_stmts;
        } if_;
        struct {
            struct expr guard;
            struct stmt *stmts;
        } while_;
        struct {
            struct expr e;
        } expr;
    } u;
};

struct func_decl {
    const char *id_start, *id_end;
    struct {
        const char *id_start, *id_end;
        struct type type;
    } *params;
};

enum top_def_type {
    TOP_DEF_IMPORT,
    TOP_DEF_STRUCT,
    TOP_DEF_FUNC,
    TOP_DEF_INTERFACE,
};
struct top_def {
    enum top_def_type type;
    union {
        struct {
            struct {
                const char *part_start, *part_end;
            } *parts;
        } import;
        struct {
            const char *id_start, *id_end;
            struct {
                const char *id_start, *id_end;
                struct type type;
            } *fields;
        } struct_def;
        struct {
            struct func_decl decl;
            struct stmt *stmts;
        } func_def;
        struct {
            const char *id_start, *id_end;
            struct func_decl *func_decls;
        } interface_def;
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
struct parser {
    struct lexer *lexer;
};

struct parser_error parser_init(struct parser *p, struct lexer *lexer);
/* *top_defs must be NULL and we will use stb_array to store the parsed top
 * definitions in it. */
struct parser_error parser_parse(struct parser *p, struct top_def **top_defs);
struct parser_error parser_deinit(struct parser *p);

#endif /* _EMBERBIT_PARSER_H_ */
