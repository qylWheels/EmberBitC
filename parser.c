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
/* parser_parse_xxx_stmt() as below won't parse suffix semicolon. */
static struct parser_error parser_parse_assign_stmt(struct parser *p,
                                                    struct stmt *stmt);
static struct parser_error parser_parse_expr_stmt(struct parser *p,
                                                  struct stmt *stmt);

static struct parser_error parser_parse_expr(struct parser *p,
                                             struct expr *expr, int32_t min_bp);
static struct parser_error parser_parse_array_expr(struct parser *p,
                                                   struct expr *expr);

static struct parser_error parser_parse_type(struct parser *p,
                                             struct type *type);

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
                    "Parser error in line %d, col %d: invalid syntax (%s)",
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
    struct stmt stmt;
    struct parser_error perr;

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
        default: {
            return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                         .line = tok.line,
                                         .col = tok.col,
                                         .u.msg = "expected statement"};
        }
    }

    /* Semicolon. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_SB_SEMICOLON) {
        return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                     .line = tok.line,
                                     .col = tok.col,
                                     .u.msg =
                                         "expected semicolon after statement"};
    }

    return (struct parser_error){.kind = PARSER_ERR_OK};
}

static struct parser_error parser_parse_assign_stmt(struct parser *p,
                                                    struct stmt *stmt) {
    struct token tok;
    struct lexer_error lerr;

    /* Identifier. */
    lerr = lexer_next_token(p->lexer, &tok);
    handle_lex_err(lerr);
    if (tok.type != TOKEN_ID) {
        /* We have already checked it in parser_parse_stmt(). */
        unreachable();
    }
    stmt->u.assign.id = strpool_get(&p->strpool, tok.u.id_start, tok.u.id_end);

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

static struct parser_error parser_nud(struct parser *p, struct expr *expr) {
    struct lexer_error lerr;
    struct parser_error perr;
    struct token tok;

    lerr = lexer_peek_token(p->lexer, &tok);
    handle_lex_err(lerr);

    switch (tok.type) {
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
        case TOKEN_SB_LEFT_SQUARE_BRACKET: {
            expr->kind = EXPR_ARRAY;
            expr->u.arr_elems = NULL;

            (void)lexer_skip_token(p->lexer);

            /* Array elements. */
            do {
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

                /* Comma. */
                lerr = lexer_next_token(p->lexer, &tok);
                if (lerr.type != PARSER_ERR_OK) {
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
            } while (true);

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
    struct expr *rhs = objpool_get(&p->exprpool);
    struct parser_error perr;

    /* Parse rhs. */
    perr = parser_parse_expr(p, rhs, rbp);
    handle_parse_err(perr);

    /* Convert operator token type to infix operator enum. */
    enum infix_op op;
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
        default: {
            return (struct parser_error){.kind = PARSER_ERR_SYNTAX,
                                         // TODO: set line and col.
                                         .u.msg = "expected valid operator"};
        }
    }

    result->kind = EXPR_INFIX;
    result->u.infix.op = op;
    result->u.infix.lhs = lhs;
    result->u.infix.rhs = rhs;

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
    struct expr elem;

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

        /* Comma. */
        lerr = lexer_next_token(p->lexer, &tok);
        if (lerr.type != PARSER_ERR_OK) {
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

static struct parser_error parser_parse_type(struct parser *p,
                                             struct type *type) {}
