#include "parser.h"

struct parser_error parser_init(struct parser *p, struct token *toks) {
    p->toks = toks;
    return (struct parser_error){0, NULL};
}

struct parser_error parser_parse(struct parser *p, struct top_def **top_defs) {}

struct parser_error parser_deinit(struct parser *p) {
    return (struct parser_error){0, NULL};
}
