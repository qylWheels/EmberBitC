#include "parser.h"
#include "lexer.h"
#include "strpool.h"
#include "utils.h"

#include "stb_ds.h"

#include <stdbool.h>

static struct parser_error parser_parse_top_def(struct parser *p,
                                                struct top_def *def);

static struct parser_error parser_parse_stmt(struct parser *p,
                                             struct stmt *stmt);
/* stmts: pointer to stb_arr of stmt, *stmts must be initialized to NULL. */
static struct parser_error parser_parse_stmt_block(struct parser *p,
                                                   struct stmt **stmts);
/* parser_parse_xxx_stmt() as below won't parse suffix semicolon. */
static struct parser_error parser_parse_assign_stmt(struct parser *p,
                                                    struct stmt *stmt);
static struct parser_error parser_parse_expr_stmt(struct parser *p,
                                                  struct stmt *stmt);
static struct parser_error parser_parse_while_stmt(struct parser *p,
                                                   struct stmt *stmt);
static struct parser_error parser_parse_if_stmt(struct parser *p,
                                                struct stmt *stmt);

static struct parser_error parser_parse_expr(struct parser *p,
                                             struct expr *expr, int32_t min_bp);
static struct parser_error parser_parse_array_expr(struct parser *p,
                                                   struct expr *expr);
static struct parser_error parser_parse_func_expr(struct parser *p,
                                                  struct expr *expr);
static struct parser_error parser_parse_class_expr(struct parser *p,
                                                   struct expr *expr);

#define handle_lex_err(lerr)                                                   \
    if (lerr.type != LEXER_ERR_OK) {                                           \
        return (struct parser_error){.kind = PARSER_ERR_LEX,                   \
                                     .line = lerr.line,                        \
                                     .col = lerr.col,                          \
                                     .u.lerr = lerr};                          \
    }

#define handle_parse_err(perr)                                                 \
    if (perr.kind != PARSER_ERR_OK) {                                          \
        return perr;                                                           \
    }

void parser_print_error_msg(struct parser_error *err) {
    switch (err->kind) {
        case PARSER_ERR_LEX:
            lexer_print_error_msg(&err->u.lerr);
            break;
        case PARSER_ERR_SYNTAX:
            fprintf(stderr,
                    "Parser error in line %llu, col %llu: invalid syntax (%s)",
                    err->line, err->col, err->u.msg);
            break;
        case PARSER_ERR_OK:
            break; /* No Error. */
        default:
            unreachable();
    };
}

struct parser_error parser_init(struct parser *p, struct lexer *lexer) {
    p->lexer = lexer;
    strpool_init(&p->strpool);
    objpool_init(&p->exprpool, sizeof(struct expr));

    /* Initialize binding power map. */
    p->bp_map = NULL;
    hmput(p->bp_map, TOKEN_SB_ADD,
          ((struct _parser_binding_power){.lbp = 500, .rbp = 501}));
    hmput(p->bp_map, TOKEN_SB_SUB,
          ((struct _parser_binding_power){.lbp = 500, .rbp = 501}));
    hmput(p->bp_map, TOKEN_SB_MUL,
          ((struct _parser_binding_power){.lbp = 510, .rbp = 511}));
    hmput(p->bp_map, TOKEN_SB_DIV,
          ((struct _parser_binding_power){.lbp = 510, .rbp = 511}));
    hmput(p->bp_map, TOKEN_SB_LESS,
          ((struct _parser_binding_power){.lbp = 490, .rbp = 491}));
    hmput(p->bp_map, TOKEN_SB_LESS_EQUAL,
          ((struct _parser_binding_power){.lbp = 490, .rbp = 491}));
    hmput(p->bp_map, TOKEN_SB_GREATER,
          ((struct _parser_binding_power){.lbp = 490, .rbp = 491}));
    hmput(p->bp_map, TOKEN_SB_GREATER_EQUAL,
          ((struct _parser_binding_power){.lbp = 490, .rbp = 491}));
    hmput(p->bp_map, TOKEN_SB_EQUAL,
          ((struct _parser_binding_power){.lbp = 480, .rbp = 481}));
    hmput(p->bp_map, TOKEN_SB_NOT_EQUAL,
          ((struct _parser_binding_power){.lbp = 480, .rbp = 481}));
    hmput(p->bp_map, TOKEN_SB_DOUBLE_OR,
          ((struct _parser_binding_power){.lbp = 420, .rbp = 421}));
    hmput(p->bp_map, TOKEN_SB_DOUBLE_AND,
          ((struct _parser_binding_power){.lbp = 430, .rbp = 431}));
    hmput(p->bp_map, TOKEN_SB_LEFT_SQUARE_BRACKET,
          ((struct _parser_binding_power){.lbp = 700, .rbp = 0}));
    hmput(p->bp_map, TOKEN_SB_LEFT_PAREN,
          ((struct _parser_binding_power){.lbp = 700, .rbp = 0}));
    hmput(p->bp_map, TOKEN_SB_DOT,
          ((struct _parser_binding_power){.lbp = 700, .rbp = 701}));

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

struct parser_error parser_deinit(struct parser *p) {
    hmfree(p->bp_map);
    objpool_deinit(&p->exprpool);
    strpool_deinit(&p->strpool);
    return (struct parser_error){.kind = PARSER_ERR_OK};
}

struct parser_error parser_parse(struct parser *p, struct top_def **top_defs) {
    struct parser_error perr;

    do {
        struct top_def top_def;
        perr = parser_parse_top_def(p, &top_def);
        handle_parse_err(perr);
        arrput(*top_defs, top_def);
    } while (perr.kind == PARSER_ERR_OK);

    /* End of file should be handled in do-while loop. */
    unreachable();
}

static struct parser_error parser_parse_top_def(struct parser *p,
                                                struct top_def *def) {
    struct parser_error perr;

    /* Parse statement. */
    struct stmt stmt;
    perr = parser_parse_stmt(p, &stmt);
    handle_parse_err(perr);
    def->type = TOP_DEF_STMT;
    def->u.stmt = stmt;

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_stmt(struct parser *p,
                                             struct stmt *stmt) {
    struct lexer_error lerr;
    struct parser_error perr;
    struct token tok;

    lerr = lexer_peek_token(p->lexer, &tok);
    handle_lex_err(lerr);

    switch (tok.type) {
        case TOKEN_ID: {
            /* Take snapshot before trying to parse. */
            struct lexer_snapshot snapshot;
            lerr = lexer_snapshot_take(p->lexer, &snapshot);
            handle_lex_err(lerr);

            /* Try parsing assign statement. */
            perr = parser_parse_assign_stmt(p, stmt);
            if (perr.kind == PARSER_ERR_OK) {
                break;
            }
            lerr = lexer_snapshot_restore(p->lexer, &snapshot);
            handle_lex_err(lerr);

            /* Try parsing expression statement. */
            perr = parser_parse_expr_stmt(p, stmt);
            if (perr.kind == PARSER_ERR_OK) {
                break;
            }
            lerr = lexer_snapshot_restore(p->lexer, &snapshot);
            handle_lex_err(lerr);

            /* All failed. */
            return perr;
        }
        case TOKEN_SB_LEFT_SQUARE_BRACKET: {
            stmt->kind = STMT_EXPR;
            perr = parser_parse_array_expr(p, &stmt->u.expr.e);
            handle_parse_err(perr);
            break;
        }
        case TOKEN_KW_PRINT: {
            stmt->kind = STMT_PRINT;
            (void)lexer_skip_token(p->lexer);

            /* Expression. */
            struct expr expr;
            perr = parser_parse_expr(p, &expr, 0);
            handle_parse_err(perr);
            stmt->u.print.e = expr;

            break;
        }
        case TOKEN_KW_RETURN: {
            stmt->kind = STMT_RETURN;
            (void)lexer_skip_token(p->lexer);

            /* Expression. */
            struct expr expr;
            perr = parser_parse_expr(p, &expr, 0);
            handle_parse_err(perr);
            stmt->u.ret = expr;

            break;
        }
        case TOKEN_KW_WHILE: {
            perr = parser_parse_while_stmt(p, stmt);
            handle_parse_err(perr);

            break;
        }
        case TOKEN_KW_IF: {
            perr = parser_parse_if_stmt(p, stmt);
            handle_parse_err(perr);

            break;
        }
        case TOKEN_KW_GC: {
            stmt->kind = STMT_GC;
            (void)lexer_skip_token(p->lexer);

            break;
        }
        default: {
            return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                         .line = tok.line,
                                         .col = tok.col,
                                         .u.msg = "expected statement"};
        }
    }

    /* Semicolon isn't required when parsing while and if statement. */
    if (stmt->kind != STMT_WHILE && stmt->kind != STMT_IF) {
        lerr = lexer_next_token(p->lexer, &tok);
        handle_lex_err(lerr);
        if (tok.type != TOKEN_SB_SEMICOLON) {
            return (struct parser_error){
                .kind = PARSER_ERR_SYNTAX,
                .line = tok.line,
                .col = tok.col,
                .u.msg = "expected semicolon after statement"};
        }
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_assign_stmt(struct parser *p,
                                                    struct stmt *stmt) {
    struct token tok;
    struct lexer_error lerr;

    /* Initialize lvalue type to ID. */
    stmt->u.assign.lvalue_type = ASSIGN_STMT_LVALUE_ID;

    /* Identifier. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_ID) {
        /* We have already checked it in parser_parse_stmt(). */
        unreachable();
    }
    stmt->u.assign.id = strpool_get(&p->strpool, tok.u.id_start, tok.u.id_end);

    /* Check next token type. */
    lerr = lexer_peek_token(p->lexer, &tok);
    handle_lex_err(lerr);
    switch (tok.type) {
        case TOKEN_SB_LEFT_SQUARE_BRACKET: {
            stmt->u.assign.lvalue_type = ASSIGN_STMT_LVALUE_INDEX;

            /* Skip '[' token. */
            (void)lexer_skip_token(p->lexer);

            /* Parse index expression. */
            struct parser_error perr;
            struct expr index_expr;
            perr = parser_parse_expr(p, &index_expr, 0);
            handle_parse_err(perr);
            stmt->u.assign.u.index = index_expr;

            /* Eat ']' token. */
            lerr = lexer_next_token(p->lexer, &tok);
            handle_lex_err(lerr);
            if (tok.type != TOKEN_SB_RIGHT_SQUARE_BRACKET) {
                return (struct parser_error){
                    .kind = PARSER_ERR_SYNTAX,
                    .line = tok.line,
                    .col = tok.col,
                    .u.msg = "expected ']' in index expression"};
            }

            break;
        }
        case TOKEN_SB_DOT: {
            stmt->u.assign.lvalue_type = ASSIGN_STMT_LVALUE_MEMBER;

            /* Skip '.' token. */
            (void)lexer_skip_token(p->lexer);

            /* Parse field identifier. */
            struct token field_id;
            lerr = lexer_next_token(p->lexer, &field_id);
            handle_lex_err(lerr);
            if (field_id.type != TOKEN_ID) {
                return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                             .line = field_id.line,
                                             .col = field_id.col,
                                             .u.msg =
                                                 "expected field identifier"};
            }
            stmt->u.assign.u.field_id = strpool_get(
                &p->strpool, field_id.u.id_start, field_id.u.id_end);

            break;
        }
        default: {
            /* Trivial case. */

            break;
        }
    }

    /* "=" */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_SB_ASSIGN) {
        return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg =
                                         "expected '=' in const definition"};
    }

    /* Expression. */
    struct expr expr;
    struct parser_error perr;
    perr = parser_parse_expr(p, &expr, 0);
    handle_parse_err(perr);

    stmt->kind = STMT_ASSIGN;
    stmt->u.assign.e = expr;

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_stmt_block(struct parser *p,
                                                   struct stmt **stmts) {
    struct token tok;
    struct lexer_error lerr;

    /* Eat '{' token. */
    lerr = lexer_next_token(p->lexer, &tok);
    if (lerr.type != LEXER_ERR_OK) {
        return (struct parser_error){.kind = PARSER_ERR_LEX,
                                     .line = lerr.line,
                                     .col = lerr.col,
                                     .u.lerr = lerr};
    }
    if (tok.type != TOKEN_SB_LEFT_CURLY_BRACE) {
        return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg =
                                         "expected '{' in statement block"};
    }

    /* Parse statement block. */
    while (true) {
        /* Check if next token is '}', if so, eat it and break. */
        lerr = lexer_peek_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            arrfree(*stmts);
            return (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
        }
        if (tok.type == TOKEN_SB_RIGHT_CURLY_BRACE) {
            (void)lexer_skip_token(p->lexer);
            break;
        }

        /* Parse statement. */
        struct stmt stmt;
        struct parser_error perr;
        perr = parser_parse_stmt(p, &stmt);
        if (perr.kind != PARSER_ERR_OK) {
            arrfree(*stmts);
            return perr;
        }
        arrput(*stmts, stmt);
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_expr_stmt(struct parser *p,
                                                  struct stmt *stmt) {
    struct expr expr;
    struct parser_error perr;

    stmt->kind = STMT_EXPR;
    perr = parser_parse_expr(p, &expr, 0);
    handle_parse_err(perr);
    stmt->u.expr.e = expr;

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_while_stmt(struct parser *p,
                                                   struct stmt *stmt) {
    struct lexer_error lerr;
    struct token tok;

    stmt->kind = STMT_WHILE;

    /* Parse 'while' keyword. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_KW_WHILE) {
        return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg = "expected 'while' keyword"};
    }

    /* Parse guard expression. */
    struct parser_error perr;
    struct expr guard;
    perr = parser_parse_expr(p, &guard, 0);
    handle_parse_err(perr);
    stmt->u.while_.guard = guard;

    /* Parse statement block. */
    stmt->u.while_.body = NULL;
    perr = parser_parse_stmt_block(p, &stmt->u.while_.body);
    if (perr.kind != PARSER_ERR_OK) {
        arrfree(stmt->u.while_.body);
        return perr;
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_if_stmt(struct parser *p,
                                                struct stmt *stmt) {
    struct lexer_error lerr;
    struct token tok;

    stmt->kind = STMT_IF;
    stmt->u.if_.then_body = NULL;
    stmt->u.if_.elifs = NULL;
    stmt->u.if_.else_body = NULL;
    struct parser_error perr;

    /* Parse 'if' keyword. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_KW_IF) {
        perr = (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg = "expected 'if' keyword"};
        goto cleanup;
    }

    /* Parse if-guard expression. */
    struct expr if_guard;
    perr = parser_parse_expr(p, &if_guard, 0);
    if (perr.kind != PARSER_ERR_OK) {
        goto cleanup;
    }
    stmt->u.if_.guard = if_guard;

    /* Parse then-body. */
    perr = parser_parse_stmt_block(p, &stmt->u.if_.then_body);
    if (perr.kind != PARSER_ERR_OK) {
        goto cleanup;
    }

    /* Parse elifs if any. */
    while (true) {
        lerr = lexer_peek_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            perr = (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
            goto cleanup;
        }
        if (tok.type != TOKEN_KW_ELIF) {
            break;
        }

        /* Skip 'elif' keyword. */
        (void)lexer_skip_token(p->lexer);

        /* Parse elif-guard expression. */
        struct expr elif_guard;
        perr = parser_parse_expr(p, &elif_guard, 0);
        if (perr.kind != PARSER_ERR_OK) {
            goto cleanup;
        }

        /* Parse elif-body. */
        struct stmt *elif_body = NULL;
        perr = parser_parse_stmt_block(p, &elif_body);
        if (perr.kind != PARSER_ERR_OK) {
            goto cleanup;
        }

        /* Store elif. */
        arrput(stmt->u.if_.elifs,
               ((struct stmt_elif){.guard = elif_guard, .body = elif_body}));
    }

    /* Parse else-body if any. */
    lerr = lexer_peek_token(p->lexer, &tok);
    if (lerr.type != LEXER_ERR_OK) {
        perr = (struct parser_error){.kind = PARSER_ERR_LEX,
                                     .line = lerr.line,
                                     .col = lerr.col,
                                     .u.lerr = lerr};
        goto cleanup;
    }
    if (tok.type == TOKEN_KW_ELSE) {
        /* Skip 'else' keyword. */
        (void)lexer_skip_token(p->lexer);

        /* Parse else-body. */
        perr = parser_parse_stmt_block(p, &stmt->u.if_.else_body);
        if (perr.kind != PARSER_ERR_OK) {
            goto cleanup;
        }
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};

cleanup:
    arrfree(stmt->u.if_.then_body);
    for (size_t i = 0; i < arrlenu(stmt->u.if_.elifs); i++) {
        arrfree(stmt->u.if_.elifs[i].body);
    }
    arrfree(stmt->u.if_.elifs);
    arrfree(stmt->u.if_.else_body);

    return perr;
}

static struct parser_error parser_nud(struct parser *p, struct expr *expr) {
    struct lexer_error lerr;
    struct parser_error perr;
    struct token tok;

    lerr = lexer_peek_token(p->lexer, &tok);
    handle_lex_err(lerr);

    switch (tok.type) {
        case TOKEN_KW_NIL: {
            expr->kind = EXPR_NIL;
            (void)lexer_skip_token(p->lexer);

            break;
        }
        case TOKEN_LIT_INT: {
            expr->kind = EXPR_INT_LIT;
            expr->u.i = tok.u.i;
            (void)lexer_skip_token(p->lexer);
            break;
        }
        case TOKEN_ID: {
            expr->kind = EXPR_ID;
            expr->u.id = strpool_get(&p->strpool, tok.u.id_start, tok.u.id_end);
            (void)lexer_skip_token(p->lexer);

            break;
        }
        case TOKEN_KW_FUNC: {
            perr = parser_parse_func_expr(p, expr);
            handle_parse_err(perr);

            break;
        }
        case TOKEN_KW_CLASS: {
            perr = parser_parse_class_expr(p, expr);
            handle_parse_err(perr);

            break;
        }
        case TOKEN_SB_LEFT_SQUARE_BRACKET: {
            perr = parser_parse_array_expr(p, expr);
            handle_parse_err(perr);

            break;
        }
        default: {
            return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                         .line = tok.line,
                                         .col = tok.col,
                                         .u.msg = "expected expression"};
        }
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_led(struct parser *p, struct expr *lhs,
                                      enum token_type op_tok_type, int32_t rbp,
                                      struct expr *result) {
    struct parser_error perr;

    /* Convert operator token type to infix operator enum. */
    enum infix_op op;
    switch (op_tok_type) {
        case TOKEN_SB_ADD:
        case TOKEN_SB_SUB:
        case TOKEN_SB_MUL:
        case TOKEN_SB_DIV:
        case TOKEN_SB_LESS:
        case TOKEN_SB_LESS_EQUAL:
        case TOKEN_SB_EQUAL:
        case TOKEN_SB_GREATER:
        case TOKEN_SB_GREATER_EQUAL:
        case TOKEN_SB_NOT_EQUAL:
        case TOKEN_SB_DOUBLE_OR:
        case TOKEN_SB_DOUBLE_AND:
        case TOKEN_SB_DOT: {
            /* Parse rhs. */
            struct expr *rhs = objpool_get(&p->exprpool);
            perr = parser_parse_expr(p, rhs, rbp);
            handle_parse_err(perr);

            switch (op_tok_type) {
                case TOKEN_SB_ADD: {
                    op = INFIX_OP_ADD;
                    break;
                }
                case TOKEN_SB_SUB: {
                    op = INFIX_OP_SUB;
                    break;
                }
                case TOKEN_SB_MUL: {
                    op = INFIX_OP_MUL;
                    break;
                }
                case TOKEN_SB_DIV: {
                    op = INFIX_OP_DIV;
                    break;
                }
                case TOKEN_SB_LESS: {
                    op = INFIX_OP_LESS;
                    break;
                }
                case TOKEN_SB_LESS_EQUAL: {
                    op = INFIX_OP_LESS_EQUAL;
                    break;
                }
                case TOKEN_SB_EQUAL: {
                    op = INFIX_OP_EQUAL;
                    break;
                }
                case TOKEN_SB_GREATER: {
                    op = INFIX_OP_GREATER;
                    break;
                }
                case TOKEN_SB_GREATER_EQUAL: {
                    op = INFIX_OP_GREATER_EQUAL;
                    break;
                }
                case TOKEN_SB_NOT_EQUAL: {
                    op = INFIX_OP_NOT_EQUAL;
                    break;
                }
                case TOKEN_SB_DOUBLE_OR: {
                    op = INFIX_OP_OR;
                    break;
                }
                case TOKEN_SB_DOUBLE_AND: {
                    op = INFIX_OP_AND;
                    break;
                }
                case TOKEN_SB_DOT: {
                    op = INFIX_OP_GET_MEMBER;
                    break;
                }
                default: {
                    unreachable();
                }
            }

            result->kind = EXPR_INFIX;
            result->u.infix.op = op;
            result->u.infix.lhs = lhs;
            result->u.infix.rhs = rhs;

            break;
        }
        case TOKEN_SB_LEFT_SQUARE_BRACKET: {
            /* Parse index. */
            struct expr *index = objpool_get(&p->exprpool);
            perr = parser_parse_expr(p, index, rbp);
            handle_parse_err(perr);

            result->kind = EXPR_SUFFIX;
            result->u.suffix.op = SUFFIX_OP_INDEX;
            result->u.suffix.e = lhs;
            result->u.suffix.u.index = index;

            /* Eat ']' token. */
            struct token tok;
            struct lexer_error lerr;
            lerr = lexer_next_token(p->lexer, &tok);
            handle_lex_err(lerr);
            if (tok.type != TOKEN_SB_RIGHT_SQUARE_BRACKET) {
                return (struct parser_error){
                    .kind = PARSER_ERR_SYNTAX,
                    .line = tok.line,
                    .col = tok.col,
                    .u.msg = "expected ']' in array index expression"};
            }

            break;
        }
        case TOKEN_SB_LEFT_PAREN: {
            result->kind = EXPR_SUFFIX;
            result->u.suffix.op = SUFFIX_OP_CALL;
            result->u.suffix.e = lhs;
            result->u.suffix.u.args = NULL;

            /* Parse arguments. */
            while (true) {
                /* Check if next token is ')'. */
                struct lexer_error lerr;
                struct token tok;
                lerr = lexer_peek_token(p->lexer, &tok);
                if (lerr.type != LEXER_ERR_OK) {
                    arrfree(result->u.suffix.u.args);
                    return (struct parser_error){.kind = PARSER_ERR_LEX,
                                                 .line = lerr.line,
                                                 .col = lerr.col,
                                                 .u.lerr = lerr};
                }
                if (tok.type == TOKEN_SB_RIGHT_PAREN) {
                    (void)lexer_skip_token(p->lexer);
                    break;
                }

                /* Parse argument. */
                struct expr arg;
                perr = parser_parse_expr(p, &arg, 0);
                if (perr.kind != PARSER_ERR_OK) {
                    arrfree(result->u.suffix.u.args);
                    return perr;
                }
                arrput(result->u.suffix.u.args, arg);

                /* Check if next token is ')'. */
                lerr = lexer_peek_token(p->lexer, &tok);
                if (lerr.type != LEXER_ERR_OK) {
                    arrfree(result->u.suffix.u.args);
                    return (struct parser_error){.kind = PARSER_ERR_LEX,
                                                 .line = lerr.line,
                                                 .col = lerr.col,
                                                 .u.lerr = lerr};
                }
                if (tok.type == TOKEN_SB_RIGHT_PAREN) {
                    (void)lexer_skip_token(p->lexer);
                    break;
                }

                /* Eat ',' token. */
                lerr = lexer_next_token(p->lexer, &tok);
                if (lerr.type != LEXER_ERR_OK) {
                    arrfree(result->u.suffix.u.args);
                    return (struct parser_error){.kind = PARSER_ERR_LEX,
                                                 .line = lerr.line,
                                                 .col = lerr.col,
                                                 .u.lerr = lerr};
                }
                if (tok.type != TOKEN_SB_COMMA) {
                    arrfree(result->u.suffix.u.args);
                    return (struct parser_error){
                        .kind = PARSER_ERR_SYNTAX,
                        .line = tok.line,
                        .col = tok.col,
                        .u.msg = "expected ',' in function call expression"};
                }
            }

            break;
        }
        default: {
            return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                         // TODO: set line and col.
                                         .u.msg = "expected valid operator"};
        }
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error
parser_parse_expr(struct parser *p, struct expr *expr, int32_t min_bp) {
    struct lexer_error lerr;
    struct parser_error perr;
    struct token op;
    struct expr *lhs = objpool_get(&p->exprpool);

    perr = parser_nud(p, lhs);
    handle_parse_err(perr);

    while (true) {
        /* Peek if next token is a registered operator. */
        lerr = lexer_peek_token(p->lexer, &op);
        handle_lex_err(lerr);
        if (!hmgetp_null(p->bp_map, op.type)) {
            break;
        }

        /* Get binding power. */
        struct _parser_binding_power bp = hmgetp(p->bp_map, op.type)->value;
        int32_t lbp = bp.lbp;
        int32_t rbp = bp.rbp;

        /* If binding power is less than minimum binding power, which means this
        operator is not able to extend the expression. */
        if (lbp < min_bp) {
            break;
        }

        /* Skip operator token. */
        (void)lexer_skip_token(p->lexer);

        /* Extend expression. */
        struct expr *result = objpool_get(&p->exprpool);
        perr = parser_led(p, lhs, op.type, rbp, result);
        handle_parse_err(perr);
        lhs = result;
    }

    *expr = *lhs;

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_array_expr(struct parser *p,
                                                   struct expr *expr) {
    struct lexer_error lerr;
    struct token tok;
    struct parser_error perr;

    expr->kind = EXPR_ARRAY;
    expr->u.arr_elems = NULL;

    /* Skip '[' token. */
    (void)lexer_skip_token(p->lexer);

    while (true) {
        /* Peek if next token is ']'. */
        lerr = lexer_peek_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            arrfree(expr->u.arr_elems);
            return (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
        }
        if (tok.type == TOKEN_SB_RIGHT_SQUARE_BRACKET) {
            (void)lexer_skip_token(p->lexer);
            break;
        }

        /* Element. */
        struct expr elem;
        perr = parser_parse_expr(p, &elem, 0);
        if (perr.kind != PARSER_ERR_OK) {
            arrfree(expr->u.arr_elems);
            return perr;
        }
        arrput(expr->u.arr_elems, elem);

        /* Peek if next token is ']'. */
        lerr = lexer_peek_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            arrfree(expr->u.arr_elems);
            return (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
        }
        if (tok.type == TOKEN_SB_RIGHT_SQUARE_BRACKET) {
            (void)lexer_skip_token(p->lexer);
            break;
        }

        /* Comma. */
        lerr = lexer_next_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            arrfree(expr->u.arr_elems);
            return (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
        }
        if (tok.type != TOKEN_SB_COMMA) {
            arrfree(expr->u.arr_elems);
            return (struct parser_error){
                .kind = PARSER_ERR_SYNTAX,
                .line = tok.line,
                .col = tok.col,
                .u.msg = "expected ',' in array expression"};
        }
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_func_expr(struct parser *p,
                                                  struct expr *expr) {
    struct lexer_error lerr;
    struct token tok;
    struct parser_error perr;

    expr->kind = EXPR_FUNC;
    expr->u.func.params = NULL;
    expr->u.func.stmts = NULL;

    /* Eat 'func' keyword. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_KW_FUNC) {
        return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg = "expected 'func' keyword"};
    }

    /* Eat '(' token. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_SB_LEFT_PAREN) {
        return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg =
                                         "expected '(' in function expression"};
    }

    /* Parse argument ids. */
    while (true) {
        /* Check if next token is ')', if so, eat it and break. */
        lerr = lexer_peek_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            arrfree(expr->u.func.params);
            return (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
        }
        if (tok.type == TOKEN_SB_RIGHT_PAREN) {
            (void)lexer_skip_token(p->lexer);
            break;
        }

        /* Parse argument id. */
        lerr = lexer_next_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            arrfree(expr->u.func.params);
            return (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
        }
        if (tok.type != TOKEN_ID) {
            arrfree(expr->u.func.params);
            return (struct parser_error){
                .kind = PARSER_ERR_SYNTAX,
                .line = tok.line,
                .col = tok.col,
                .u.msg = "expected argument identifier in function expression"};
        }
        arrput(expr->u.func.params,
               strpool_get(&p->strpool, tok.start, tok.end));

        /* Check if next token is ')', if so, eat it and break. */
        lerr = lexer_peek_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            arrfree(expr->u.func.params);
            return (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
        }
        if (tok.type == TOKEN_SB_RIGHT_PAREN) {
            (void)lexer_skip_token(p->lexer);
            break;
        }

        /* Comma. */
        lerr = lexer_next_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            arrfree(expr->u.func.params);
            return (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
        }
        if (tok.type != TOKEN_SB_COMMA) {
            arrfree(expr->u.func.params);
            return (struct parser_error){
                .kind = PARSER_ERR_SYNTAX,
                .line = tok.line,
                .col = tok.col,
                .u.msg = "expected ',' in function parameter list"};
        }
    }

    /* Parse statement block. */
    expr->u.func.stmts = NULL;
    perr = parser_parse_stmt_block(p, &expr->u.func.stmts);
    handle_parse_err(perr);

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_class_expr(struct parser *p,
                                                   struct expr *expr) {
    struct lexer_error lerr;
    struct token tok;
    struct parser_error perr;

    expr->kind = EXPR_CLASS;
    expr->u.class_fields = NULL;

    /* Parse 'class' keyword. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_KW_CLASS) {
        return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg = "expected class keyword"};
    }

    /* Eat '{' token. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_SB_LEFT_CURLY_BRACE) {
        return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg = "expected '{' token"};
    }

    /* Parse class body. */
    while (true) {
        /* If next token is '}', then we have reached the end of class body. */
        lerr = lexer_peek_token(p->lexer, &tok);
        if (lerr.type != LEXER_ERR_OK) {
            perr = (struct parser_error){.kind = PARSER_ERR_LEX,
                                         .line = lerr.line,
                                         .col = lerr.col,
                                         .u.lerr = lerr};
            goto cleanup;
        }
        if (tok.type == TOKEN_SB_RIGHT_CURLY_BRACE) {
            (void)lexer_skip_token(p->lexer);
            break;
        }

        /* Parse one class field. */
        struct stmt field;
        /* Must use parser_parse_stmt() instead of parser_parse_assign_stmt()
         * because the former can eat ';' token. */
        perr = parser_parse_stmt(p, &field);
        if (perr.kind != PARSER_ERR_OK) {
            goto cleanup;
        }
        if (field.kind != STMT_ASSIGN ||
            field.u.assign.lvalue_type != ASSIGN_STMT_LVALUE_ID) {
            perr = (struct parser_error){
                .kind = PARSER_ERR_SYNTAX,
                .line = tok.line,
                .col = tok.col,
                .u.msg = "expected '<id> = <expr>' for class field"};
            goto cleanup;
        }
        struct expr *e = objpool_get(&p->exprpool);
        e->kind = field.u.assign.e.kind;
        e->u = field.u.assign.e.u;
        shput(expr->u.class_fields, field.u.assign.id, e);
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};

cleanup:
    arrfree(expr->u.class_fields);
    return perr;
}
