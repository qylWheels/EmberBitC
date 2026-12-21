#include "lexer.h"

struct lexer_error lexer_init(struct lexer *l, const char *src) {}

struct lexer_error lexer_next_token(struct lexer *l, struct token **tok) {}

struct lexer_error lexer_next_n_tokens(struct lexer *l, uint64_t n,
                                       struct token ***toks) {}

struct lexer_error lexer_peek_next_token(struct lexer *l, struct token **tok) {}

struct lexer_error lexer_peek_next_n_tokens(struct lexer *l, uint64_t n,
                                            struct token ***toks) {}
