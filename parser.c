#include "parser.h"
#include "lexer.h"

#include "stb_ds.h"

static struct parser_error parser_parse_top_def(struct parser *p,
                                                struct top_def *def);
static struct parser_error parser_parse_stmt(struct parser *p,
                                             struct stmt *stmt);
static struct parser_error parser_parse_expr(struct parser *p,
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

struct parser_error parser_init(struct parser *p, struct lexer *lexer) {
    p->lexer = lexer;
    return (struct parser_error){0, NULL};
}

struct parser_error parser_parse(struct parser *p, struct top_def **top_defs) {
    struct lexer_error lerr;

    struct token tok;
    lerr = lexer_next_token(p->lexer, &tok);
    if (lerr.type != LEXER_ERR_OK) {
        return (struct parser_error){.kind = PARSER_ERR_LEX,
                                     .line = lerr.line,
                                     .col = lerr.col,
                                     .u.lerr = lerr};
    }

    /* Parse struct. */
    if (tok.type == TOKEN_KW_STRUCT) {
    }

    /* Parse interface. */
    if (tok.type == TOKEN_KW_INTERFACE) {
    }

    /* Parse function. */
    if (tok.type == TOKEN_KW_FUNC) {
    }
}

struct parser_error parser_deinit(struct parser *p) {
    return (struct parser_error){0, NULL};
}
