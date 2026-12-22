#include "lexer.h"

#define STB_DS_IMPLEMENTATION
#include "stb_ds.h"

#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct keyword_info {
    size_t len;
    enum token_type type;
};

struct symbol_info {
    size_t len;
    enum token_type type;
};

struct {
    const char *key;
    struct keyword_info value;
} *keywords = NULL;

struct {
    const char *key;
    struct symbol_info value;
} *symbols = NULL;

struct lexer_error lexer_init(struct lexer *l, const char *src) {
    /* Initialize lexer states. */
    l->line = 0;
    l->col = 0;
    l->_curr = src;

    /* Initialize keywords. */
    shput(keywords, "var", ((struct keyword_info){3, TOKEN_KW_VAR}));
    shput(keywords, "const", ((struct keyword_info){5, TOKEN_KW_CONST}));
    shput(keywords, "if", ((struct keyword_info){2, TOKEN_KW_IF}));
    shput(keywords, "else", ((struct keyword_info){4, TOKEN_KW_ELSE}));
    shput(keywords, "while", ((struct keyword_info){5, TOKEN_KW_WHILE}));
    shput(keywords, "struct", ((struct keyword_info){6, TOKEN_KW_STRUCT}));
    shput(keywords, "func", ((struct keyword_info){4, TOKEN_KW_FUNC}));
    shput(keywords, "return", ((struct keyword_info){6, TOKEN_KW_RETURN}));
    shput(keywords, "static_methods",
          ((struct keyword_info){14, TOKEN_KW_STATIC_METHODS}));
    shput(keywords, "methods", ((struct keyword_info){7, TOKEN_KW_METHODS}));
    shput(keywords, "interface",
          ((struct keyword_info){9, TOKEN_KW_INTEREFACE}));
    shput(keywords, "interfaces",
          ((struct keyword_info){10, TOKEN_KW_INTEREFACES}));

    /* Initialize symbols. */
    shput(symbols, "<=", ((struct symbol_info){2, TOKEN_SB_LESS_EQUAL}));
    shput(symbols, "==", ((struct symbol_info){2, TOKEN_SB_EQUAL}));
    shput(symbols, ">=", ((struct symbol_info){2, TOKEN_SB_GREATER_EQUAL}));
    shput(symbols, "!=", ((struct symbol_info){2, TOKEN_SB_NOT_EQUAL}));
    shput(symbols, "::", ((struct symbol_info){2, TOKEN_SB_DOUBLE_COLON}));
    shput(symbols, "->", ((struct symbol_info){2, TOKEN_SB_ARROW}));
    shput(symbols, "<", ((struct symbol_info){1, TOKEN_SB_LESS}));
    shput(symbols, "=", ((struct symbol_info){1, TOKEN_SB_ASSIGN}));
    shput(symbols, ">", ((struct symbol_info){1, TOKEN_SB_GREATER}));
    shput(symbols, "+", ((struct symbol_info){1, TOKEN_SB_ADD}));
    shput(symbols, "-", ((struct symbol_info){1, TOKEN_SB_SUB}));
    shput(symbols, "*", ((struct symbol_info){1, TOKEN_SB_MUL}));
    shput(symbols, "/", ((struct symbol_info){1, TOKEN_SB_DIV}));
    shput(symbols, "&", ((struct symbol_info){1, TOKEN_SB_AND}));
    shput(symbols, ".", ((struct symbol_info){1, TOKEN_SB_DOT}));
    shput(symbols, "(", ((struct symbol_info){1, TOKEN_SB_LEFT_PAREN}));
    shput(symbols, ")", ((struct symbol_info){1, TOKEN_SB_RIGHT_PAREN}));
    shput(symbols, "{", ((struct symbol_info){1, TOKEN_SB_LEFT_CURLY_BRACE}));
    shput(symbols, "}", ((struct symbol_info){1, TOKEN_SB_RIGHT_CURLY_BRACE}));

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

    struct lexer_error err = lexer_peek_next_n_tokens(l, n, toks);
    if (err.type != LEXER_ERR_OK) {
        return err;
    }

    // Push current position forward.
    l->_curr = toks[n - 1].end;
    l->line = toks[n - 1].line;
    l->col = toks[n - 1].col + (toks[n - 1].end - toks[n - 1].start);

    return err;
}

struct lexer_error lexer_peek_next_token(const struct lexer *l,
                                         struct token *tok) {
    return lexer_peek_next_n_tokens(l, 1, tok);
}

struct lexer_error lexer_peek_next_n_tokens(const struct lexer *l, uint64_t n,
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
        for (int i = 0; i < shlen(keywords); i++) {
            if (strncmp(p, keywords[i].key, keywords[i].value.len) == 0) {
                tok->type = keywords[i].value.type;
                tok->start = p;
                tok->end = p + keywords[i].value.len;
                tok->line = line;
                tok->col = col;
                col += keywords[i].value.len;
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
        for (int i = 0; i < shlen(symbols); i++) {
            if (strncmp(p, symbols[i].key, symbols[i].value.len) == 0) {
                tok->type = symbols[i].value.type;
                tok->start = p;
                tok->end = p + symbols[i].value.len;
                tok->line = line;
                tok->col = col;
                col += symbols[i].value.len;
                is_symbol = true;
            }
        }
        if (is_symbol) {
            continue;
        }

        return (struct lexer_error){.type = LEXER_ERR_INVALID_TOKEN,
                                    .line = line,
                                    .col = col,
                                    .start = p};
    }

    return (struct lexer_error){.type = LEXER_ERR_OK};
}
