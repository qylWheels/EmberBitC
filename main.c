#include "lexer.h"
#include "parser.h"

#include <stdio.h>

int main(void) {
    const char *input = "this_is_a_var";

    struct lexer lexer;
    lexer_init(&lexer, input);

    struct parser parser;
    parser_init(&parser, &lexer);

    struct parser_error err = parser_parse(&parser, NULL);

    lexer_deinit(&lexer);

    return 0;
}
