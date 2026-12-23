#include "lexer.h"

#include <stdio.h>

int main(void) {
    const char *input = "func add(var a: int, var b: int) int {\n"
                        "    return a + b;\n"
                        "}";

    struct lexer lexer;
    lexer_init(&lexer, input);

    while (1) {
        struct token tok;
        struct lexer_error err = lexer_next_token(&lexer, &tok);
        if (err.type != LEXER_ERR_OK) {
            printf("Error in line %llu, col %llu: %s\n", err.line, err.col,
                   err.start);
            break;
        }
        printf("%.*s\n", (int)(tok.end - tok.start), tok.start);
    }

    lexer_deinit(&lexer);

    return 0;
}
