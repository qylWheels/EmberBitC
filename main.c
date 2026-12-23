#include "interpreter.h"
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
    (void)parser_parse(&parser, &top_defs);
    printf("kw=const, id=%s, e=%lld\n", top_defs[0].u.stmt.u.const_def.id,
           top_defs[0].u.stmt.u.const_def.e.u.i);

    /* Interpret. */
    struct interpreter interp;
    interpreter_init(&interp, &top_defs);
    interpreter_run(&interp);

    parser_deinit(&parser);
    lexer_deinit(&lexer);

    return 0;
}
