#include "lexer.h"
#include "parser.h"

#include <stdio.h>

int main(void) {
    const char *input = "const a = 10";

    struct lexer lexer;
    lexer_init(&lexer, input);

    struct parser parser;
    parser_init(&parser, &lexer);

    struct top_def *top_defs = NULL;
    parser_parse(&parser, &top_defs);

    parser_deinit(&parser);
    lexer_deinit(&lexer);

    return 0;
}
