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

/**
 * @brief Skip whitespace characters.
 *
 * @param currptr Current character pointer.
 * @param line Line number.
 * @param col Column number.
 */
#define SKIP_WHITESPACE(currptr, line, col)                                    \
    while (isspace(*currptr)) {                                                \
        if (*currptr == '\n') {                                                \
            line++;                                                            \
            col = 0;                                                           \
        } else {                                                               \
            col++;                                                             \
        }                                                                      \
        currptr++;                                                             \
    }

#define SKIP_COMMENT(currptr, line, col)                                       \
    if (*currptr == '#') {                                                     \
        while (*currptr != '\n') {                                             \
            col++;                                                             \
            currptr++;                                                         \
        }                                                                      \
        /* Skip '\n'. */                                                       \
        line++;                                                                \
        col = 0;                                                               \
        currptr++;                                                             \
    }

void lexer_print_error_msg(struct lexer_error *err) {
    struct strpool pool;
    strpool_init(&pool);

    switch (err->type) {
        case LEXER_ERR_EOF:
            fprintf(stderr, "Lexer error in line %llu, col %llu: EOF",
                    err->line, err->col);
            break;
        case LEXER_ERR_INVALID_TOKEN:
            fprintf(
                stderr, "Lexer error in line %llu, col %llu: invalid token %s",
                err->line, err->col, strpool_get(&pool, err->start, err->end));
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
    shput(l->_keywords, "elif", ((struct _keyword_info){4, TOKEN_KW_ELIF}));
    shput(l->_keywords, "else", ((struct _keyword_info){4, TOKEN_KW_ELSE}));
    shput(l->_keywords, "while", ((struct _keyword_info){5, TOKEN_KW_WHILE}));
    shput(l->_keywords, "class", ((struct _keyword_info){5, TOKEN_KW_CLASS}));
    shput(l->_keywords, "func", ((struct _keyword_info){4, TOKEN_KW_FUNC}));
    shput(l->_keywords, "return", ((struct _keyword_info){6, TOKEN_KW_RETURN}));
    shput(l->_keywords, "print", ((struct _keyword_info){5, TOKEN_KW_PRINT}));
    shput(l->_keywords, "gc", ((struct _keyword_info){2, TOKEN_KW_GC}));

    /* Initialize symbols. */
    shput(l->_symbols, "<=", ((struct _symbol_info){2, TOKEN_SB_LESS_EQUAL}));
    shput(l->_symbols, "==", ((struct _symbol_info){2, TOKEN_SB_EQUAL}));
    shput(l->_symbols,
          ">=", ((struct _symbol_info){2, TOKEN_SB_GREATER_EQUAL}));
    shput(l->_symbols, "!=", ((struct _symbol_info){2, TOKEN_SB_NOT_EQUAL}));
    shput(l->_symbols, "||", ((struct _symbol_info){2, TOKEN_SB_DOUBLE_OR}));
    shput(l->_symbols, "&&", ((struct _symbol_info){2, TOKEN_SB_DOUBLE_AND}));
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
    shput(l->_symbols, "\"", ((struct _symbol_info){1, TOKEN_SB_QUOTE}));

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

    while (true) {
        if (!isspace(*l->_curr) && *l->_curr != '#') {
            break;
        }

        /* Skip whitespace. */
        SKIP_WHITESPACE(l->_curr, l->line, l->col);

        /* Skip comments, comments are single line. */
        SKIP_COMMENT(l->_curr, l->line, l->col);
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

    for (uint64_t i = 0; i < n; i++) {
        struct token *tok = &toks[i];

        /* Longest match. */
        size_t longest_match_len = 0;
        int longest_match_type = -1;
        const char *longest_id_end = NULL;
        int64_t longest_int = 0;

        while (true) {
            if (!isspace(*p) && *p != '#') {
                break;
            }

            /* Skip whitespace. */
            SKIP_WHITESPACE(p, line, col);

            /* Skip comments, comments are single line. */
            SKIP_COMMENT(p, line, col);
        }

        /* Keywords */
        for (int i = 0; i < shlen(l->_keywords); i++) {
            size_t len = l->_keywords[i].value._len;
            if (len > longest_match_len &&
                strncmp(p, l->_keywords[i].key, len) == 0) {
                longest_match_len = len;
                longest_match_type = l->_keywords[i].value._type;
            }
        }

        /* Symbol */
        for (int j = 0; j < shlen(l->_symbols); j++) {
            size_t len = l->_symbols[j].value._len;
            if (len > longest_match_len &&
                strncmp(p, l->_symbols[j].key, len) == 0) {
                longest_match_len = len;
                longest_match_type = l->_symbols[j].value._type;
            }
        }

        /* Identifier */
        if (isalpha(*p) || *p == '_') {
            const char *q = p;
            while (isalnum(*q) || *q == '_') {
                q++;
            }
            size_t len = (size_t)(q - p);
            if (len > longest_match_len) {
                longest_match_len = len;
                longest_match_type = TOKEN_ID;
                longest_id_end = q;
            }
        }

        /* Integer literal */
        if (isdigit(*p)) {
            char *q = NULL;
            long long v = strtoll(p, &q, 10);
            size_t len = (size_t)(q - p);
            if (len > longest_match_len) {
                longest_match_len = len;
                longest_match_type = TOKEN_LIT_INT;
                longest_int = v;
            }
        }

        /* Longest match has been found. */
        if (longest_match_type != -1 && longest_match_len > 0) {
            tok->type = longest_match_type;
            tok->start = p;
            tok->end = p + longest_match_len;
            tok->line = line;
            tok->col = col;

            if (longest_match_type == TOKEN_ID) {
                tok->u.id_start = p;
                tok->u.id_end = longest_id_end;
            } else if (longest_match_type == TOKEN_LIT_INT) {
                tok->u.i = longest_int;
            }

            col += (int)longest_match_len;
            p = tok->end;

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

struct lexer_error lexer_parse_next_str_lit(struct lexer *l,
                                            struct token *tok) {
    uint64_t start_line = l->line, start_col = l->col;
    const char *start = l->_curr;

    while (*l->_curr != '"') {
        if (*l->_curr == '\n') {
            l->line++;
            l->col = 0;
        } else {
            l->col++;
        }
        l->_curr++;
    }

    tok->type = TOKEN_LIT_STR;
    tok->start = start;
    tok->end = l->_curr;
    tok->line = start_line;
    tok->col = start_col;
    tok->u.str_start = tok->start;
    tok->u.str_end = tok->end;

    return (struct lexer_error){.type = LEXER_ERR_OK};
}

struct lexer_error lexer_parse_peek_str_lit(struct lexer *l,
                                            struct token *tok) {
    uint64_t line = l->line, col = l->col;
    const char *p = l->_curr;

    while (*p != '"') {
        if (*p == '\n') {
            line++;
            col = 0;
        } else {
            col++;
        }
        p++;
    }

    tok->type = TOKEN_LIT_STR;
    tok->start = l->_curr;
    tok->end = p;
    tok->line = l->line;
    tok->col = l->col;
    tok->u.str_start = tok->start;
    tok->u.str_end = tok->end;

    return (struct lexer_error){.type = LEXER_ERR_OK};
}
