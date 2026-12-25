#include "lexer.h"
#include "strpool.h"
#include "utils.h"

#define STB_DS_IMPLEMENTATION
#include "stb_ds.h"

#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void lexer_print_error_msg(struct lexer_error *err) {
    struct strpool pool;
    strpool_init(&pool);

    switch (err->type) {
        case LEXER_ERR_EOF:
            fprintf(stderr, "Lexer error in line %d, col %d: EOF", err->line,
                    err->col);
            break;
        case LEXER_ERR_INVALID_TOKEN:
            fprintf(stderr, "Lexer error in line %d, col %d: invalid token %s",
                    err->line, err->col,
                    strpool_get(&pool, err->start, err->end));
            break;
        case LEXER_ERR_OK:
            break; /* No Error. */
        default:
            unreachable();
    };

    strpool_deinit(&pool);
}

struct lexer_error lexer_init(struct lexer *l, const char *src) {
    /* Initialize lexer states. */
    l->_keywords = NULL;
    l->_symbols = NULL;
    l->line = 0;
    l->col = 0;
    l->_curr = src;

    /* Initialize keywords. */
    shput(l->_keywords, "nil", ((struct _keyword_info){3, TOKEN_KW_NIL}));
    shput(l->_keywords, "if", ((struct _keyword_info){2, TOKEN_KW_IF}));
    shput(l->_keywords, "else", ((struct _keyword_info){4, TOKEN_KW_ELSE}));
    shput(l->_keywords, "while", ((struct _keyword_info){5, TOKEN_KW_WHILE}));
    shput(l->_keywords, "struct", ((struct _keyword_info){6, TOKEN_KW_STRUCT}));
    shput(l->_keywords, "func", ((struct _keyword_info){4, TOKEN_KW_FUNC}));
    shput(l->_keywords, "return", ((struct _keyword_info){6, TOKEN_KW_RETURN}));
    shput(l->_keywords, "print", ((struct _keyword_info){5, TOKEN_KW_PRINT}));
    shput(l->_keywords, "static_methods",
          ((struct _keyword_info){14, TOKEN_KW_STATIC_METHODS}));
    shput(l->_keywords, "methods",
          ((struct _keyword_info){7, TOKEN_KW_METHODS}));
    shput(l->_keywords, "interface",
          ((struct _keyword_info){9, TOKEN_KW_INTERFACE}));
    shput(l->_keywords, "interfaces",
          ((struct _keyword_info){10, TOKEN_KW_INTERFACES}));

    /* Initialize symbols. */
    shput(l->_symbols, "<=", ((struct _symbol_info){2, TOKEN_SB_LESS_EQUAL}));
    shput(l->_symbols, "==", ((struct _symbol_info){2, TOKEN_SB_EQUAL}));
    shput(l->_symbols,
          ">=", ((struct _symbol_info){2, TOKEN_SB_GREATER_EQUAL}));
    shput(l->_symbols, "!=", ((struct _symbol_info){2, TOKEN_SB_NOT_EQUAL}));
    shput(l->_symbols, "::", ((struct _symbol_info){2, TOKEN_SB_DOUBLE_COLON}));
    shput(l->_symbols, "->", ((struct _symbol_info){2, TOKEN_SB_ARROW}));
    shput(l->_symbols, "<", ((struct _symbol_info){1, TOKEN_SB_LESS}));
    shput(l->_symbols, "=", ((struct _symbol_info){1, TOKEN_SB_ASSIGN}));
    shput(l->_symbols, ">", ((struct _symbol_info){1, TOKEN_SB_GREATER}));
    shput(l->_symbols, "+", ((struct _symbol_info){1, TOKEN_SB_ADD}));
    shput(l->_symbols, "-", ((struct _symbol_info){1, TOKEN_SB_SUB}));
    shput(l->_symbols, "*", ((struct _symbol_info){1, TOKEN_SB_MUL}));
    shput(l->_symbols, "/", ((struct _symbol_info){1, TOKEN_SB_DIV}));
    shput(l->_symbols, "&", ((struct _symbol_info){1, TOKEN_SB_AND}));
    shput(l->_symbols, ",", ((struct _symbol_info){1, TOKEN_SB_COMMA}));
    shput(l->_symbols, ".", ((struct _symbol_info){1, TOKEN_SB_DOT}));
    shput(l->_symbols, ";", ((struct _symbol_info){1, TOKEN_SB_SEMICOLON}));
    shput(l->_symbols, ":", ((struct _symbol_info){1, TOKEN_SB_COLON}));
    shput(l->_symbols, "(", ((struct _symbol_info){1, TOKEN_SB_LEFT_PAREN}));
    shput(l->_symbols, ")", ((struct _symbol_info){1, TOKEN_SB_RIGHT_PAREN}));
    shput(l->_symbols, "[",
          ((struct _symbol_info){1, TOKEN_SB_LEFT_SQUARE_BRACKET}));
    shput(l->_symbols, "]",
          ((struct _symbol_info){1, TOKEN_SB_RIGHT_SQUARE_BRACKET}));
    shput(l->_symbols, "{",
          ((struct _symbol_info){1, TOKEN_SB_LEFT_CURLY_BRACE}));
    shput(l->_symbols, "}",
          ((struct _symbol_info){1, TOKEN_SB_RIGHT_CURLY_BRACE}));

    return (struct lexer_error){.type = LEXER_ERR_OK};
}

struct lexer_error lexer_deinit(struct lexer *l) {
    shfree(l->_keywords);
    shfree(l->_symbols);

    return (struct lexer_error){.type = LEXER_ERR_OK};
}

struct lexer_error lexer_snapshot_take(struct lexer *l,
                                       struct lexer_snapshot *snapshot) {
    snapshot->line = l->line;
    snapshot->col = l->col;
    snapshot->_curr = l->_curr;
    return (struct lexer_error){.type = LEXER_ERR_OK};
}

struct lexer_error
lexer_snapshot_restore(struct lexer *l, const struct lexer_snapshot *snapshot) {
    l->line = snapshot->line;
    l->col = snapshot->col;
    l->_curr = snapshot->_curr;
    return (struct lexer_error){.type = LEXER_ERR_OK};
}

struct lexer_error lexer_next_token(struct lexer *l, struct token *tok) {
    return lexer_next_n_tokens(l, 1, tok);
}

struct lexer_error lexer_next_n_tokens(struct lexer *l, uint64_t n,
                                       struct token *toks) {
    /* Skip whitespace. */
    while (isspace(*l->_curr)) {
        if (*l->_curr == '\n') {
            l->line++;
            l->col = 0;
        } else {
            l->col++;
        }
        l->_curr++;
    }

    struct lexer_error err = lexer_peek_n_tokens(l, n, toks);
    if (err.type != LEXER_ERR_OK) {
        return err;
    }

    // Push current position forward.
    l->_curr = toks[n - 1].end;
    l->line = toks[n - 1].line;
    l->col = toks[n - 1].col + (toks[n - 1].end - toks[n - 1].start);

    return err;
}

struct lexer_error lexer_peek_token(const struct lexer *l, struct token *tok) {
    return lexer_peek_n_tokens(l, 1, tok);
}

struct lexer_error lexer_peek_n_tokens(const struct lexer *l, uint64_t n,
                                       struct token *toks) {
    const char *p = l->_curr;
    /* Store current line and column number temporarily because lexer is
     * const in peek mode. */
    uint64_t line = l->line, col = l->col;

    for (int i = 0; i < n; i++) {
        struct token *tok = &toks[i];

        /* Skip whitespace. */
        while (isspace(*p)) {
            if (*p == '\n') {
                line++;
                col = 0;
            } else {
                col++;
            }
            p++;
        }

        /* Keywords */
        bool is_keyword = false;
        for (int i = 0; i < shlen(l->_keywords); i++) {
            if (strncmp(p, l->_keywords[i].key, l->_keywords[i].value._len) ==
                0) {
                tok->type = l->_keywords[i].value._type;
                tok->start = p;
                tok->end = p + l->_keywords[i].value._len;
                tok->line = line;
                tok->col = col;
                col += l->_keywords[i].value._len;
                is_keyword = true;
            }
        }
        if (is_keyword) {
            continue;
        }

        /* Identifier */
        if (isalpha(*p) || *p == '_') {
            const char *q = p;
            while (isalnum(*q) || *q == '_') {
                q++;
            }
            tok->type = TOKEN_ID;
            tok->start = p;
            tok->end = q;
            tok->line = line;
            tok->col = col;
            tok->u.id_start = p;
            tok->u.id_end = q;
            col += (q - p);
            continue;
        }

        /* Integer literal */
        if (isdigit(*p)) {
            char *q = NULL;
            tok->u.i = strtoll(p, &q, 10);
            tok->type = TOKEN_LIT_INT;
            tok->start = p;
            tok->end = q;
            tok->line = line;
            tok->col = col;
            col += (q - p);
            continue;
        }

        /* Symbol */
        bool is_symbol = false;
        for (int i = 0; i < shlen(l->_symbols); i++) {
            if (strncmp(p, l->_symbols[i].key, l->_symbols[i].value._len) ==
                0) {
                tok->type = l->_symbols[i].value._type;
                tok->start = p;
                tok->end = p + l->_symbols[i].value._len;
                tok->line = line;
                tok->col = col;
                col += l->_symbols[i].value._len;
                is_symbol = true;
            }
        }
        if (is_symbol) {
            continue;
        }

        /* End of file */
        if (*p == '\0') {
            tok->type = TOKEN_EOF;
            tok->start = p;
            tok->end = p;
            tok->line = line;
            tok->col = col;
            return (struct lexer_error){.type = LEXER_ERR_EOF};
        }

        return (struct lexer_error){.type = LEXER_ERR_INVALID_TOKEN,
                                    .line = line,
                                    .col = col,
                                    .start = p};
    }

    return (struct lexer_error){.type = LEXER_ERR_OK};
}

struct lexer_error lexer_skip_token(struct lexer *l) {
    struct token tok;
    return lexer_next_token(l, &tok);
}

struct lexer_error lexer_skip_n_tokens(struct lexer *l, uint64_t n) {
    struct token *toks = malloc(sizeof(*toks) * n);
    struct lexer_error err = lexer_next_n_tokens(l, n, toks);
    free(toks);
    return err;
}
