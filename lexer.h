#ifndef _EMBERBIT_LEXER_H_
#define _EMBERBIT_LEXER_H_

#include <stdint.h>

enum token_type {
    /* Keywords */
    TOKEN_KW_NIL = 0,
    TOKEN_KW_IF,
    TOKEN_KW_ELIF,
    TOKEN_KW_ELSE,
    TOKEN_KW_WHILE,
    TOKEN_KW_CLASS,
    TOKEN_KW_FUNC,
    TOKEN_KW_RETURN,
    TOKEN_KW_PRINT,
    TOKEN_KW_GC,

    /* Symbols */
    TOKEN_SB_LESS,
    TOKEN_SB_LESS_EQUAL,
    TOKEN_SB_EQUAL,
    TOKEN_SB_GREATER,
    TOKEN_SB_GREATER_EQUAL,
    TOKEN_SB_NOT_EQUAL,
    TOKEN_SB_DOUBLE_OR,
    TOKEN_SB_DOUBLE_AND,
    TOKEN_SB_ASSIGN,
    TOKEN_SB_ADD,
    TOKEN_SB_SUB,
    TOKEN_SB_MUL,
    TOKEN_SB_DIV,
    TOKEN_SB_AND,
    TOKEN_SB_COLON,
    TOKEN_SB_DOUBLE_COLON,
    TOKEN_SB_COMMA,
    TOKEN_SB_DOT,
    TOKEN_SB_SEMICOLON,
    TOKEN_SB_ARROW,
    TOKEN_SB_LEFT_PAREN,
    TOKEN_SB_RIGHT_PAREN,
    TOKEN_SB_LEFT_SQUARE_BRACKET,
    TOKEN_SB_RIGHT_SQUARE_BRACKET,
    TOKEN_SB_LEFT_CURLY_BRACE,
    TOKEN_SB_RIGHT_CURLY_BRACE,
    TOKEN_SB_QUOTE,

    /* Literals */
    TOKEN_LIT_INT,
    TOKEN_LIT_STR,

    /* Identifiers */
    TOKEN_ID,

    /* End of file */
    TOKEN_EOF,
};
struct token {
    enum token_type type;
    const char *start, *end; /* [start, end) */
    /* Line and column number of the start of the token, 0-based. */
    uint64_t line, col;
    union {
        int64_t i;
        struct {
            const char *id_start, *id_end; /* [id_start, id_end) */
        };
        struct {
            const char *str_start, *str_end; /* [str_start, str_end) */
        };
    } u;
};

enum lexer_error_type {
    LEXER_ERR_OK = 0,
    LEXER_ERR_INVALID_TOKEN,
    LEXER_ERR_EOF,
};
struct lexer_error {
    enum lexer_error_type type;
    uint64_t line, col;
    const char *start, *end; /* [start, end) */
};
struct _keyword_info {
    size_t _len;
    enum token_type _type;
};
struct _symbol_info {
    size_t _len;
    enum token_type _type;
};
struct lexer_snapshot {
    uint64_t line, col;
    const char *_curr;
};
struct lexer {
    struct {
        const char *key;
        struct _keyword_info value;
    } *_keywords;

    struct {
        const char *key;
        struct _symbol_info value;
    } *_symbols;

    uint64_t line, col;
    const char *_curr;
};

/* Error reporting. */
void lexer_print_error_msg(struct lexer_error *err);

struct lexer_error lexer_init(struct lexer *l, const char *src);
struct lexer_error lexer_deinit(struct lexer *l);
struct lexer_error lexer_snapshot_take(struct lexer *l,
                                       struct lexer_snapshot *snapshot);
struct lexer_error
lexer_snapshot_restore(struct lexer *l, const struct lexer_snapshot *snapshot);
struct lexer_error lexer_next_token(struct lexer *l, struct token *tok);
struct lexer_error lexer_next_n_tokens(struct lexer *l, uint64_t n,
                                       struct token *toks);
struct lexer_error lexer_peek_token(const struct lexer *l, struct token *tok);
struct lexer_error lexer_peek_n_tokens(const struct lexer *l, uint64_t n,
                                       struct token *toks);
struct lexer_error lexer_skip_token(struct lexer *l);
struct lexer_error lexer_skip_n_tokens(struct lexer *l, uint64_t n);

/* XXX: Only these two functions is able to parse string literal, i.e.
 * characters between a pair of quotes. */
struct lexer_error lexer_parse_next_str_lit(struct lexer *l, struct token *tok);
struct lexer_error lexer_parse_peek_str_lit(struct lexer *l, struct token *tok);

#endif /* _EMBERBIT_LEXER_H_ */
