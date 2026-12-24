#include "interpreter.h"
#include "lexer.h"
#include "parser.h"

#include "stb_ds.h"

#include <stdio.h>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <input>\n", argv[0]);
        return 1;
    }

    /* Read file. */
    FILE *fp = fopen(argv[1], "rb");
    if (fp == NULL) {
        fprintf(stderr, "Failed to open file %s\n", argv[1]);
        return 1;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fprintf(stderr, "Failed to seek file %s\n", argv[1]);
        fclose(fp);
        return 1;
    }
    int64_t fsize = ftell(fp);
    if (fsize < 0) {
        fprintf(stderr, "Failed to get file size %s\n", argv[1]);
        fclose(fp);
        return 1;
    }
    char *input = calloc(1, fsize + 10);
    if (input == NULL) {
        fprintf(stderr, "Failed to allocate memory for input\n");
        return 1;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        fprintf(stderr, "Failed to seek file %s\n", argv[1]);
        fclose(fp);
        return 1;
    }
    size_t read = fread(input, 1, fsize, fp);
    if (read != (size_t)fsize) {
        fprintf(stderr, "Failed to read file %s\n", argv[1]);
        fclose(fp);
        return 1;
    }

    struct lexer lexer;
    lexer_init(&lexer, input);

    struct parser parser;
    parser_init(&parser, &lexer);

    struct top_def *top_defs = NULL;
    struct parser_error perr = parser_parse(&parser, &top_defs);
    if (perr.kind != PARSER_ERR_OK &&
        (perr.kind != PARSER_ERR_LEX || perr.u.lerr.type != LEXER_ERR_EOF)) {
        parser_print_error_msg(&perr);
        return 1;
    }

    /* Interpret. */
    struct interpreter interp;
    interpreter_init(&interp, &top_defs);
    interpreter_run(&interp);

    int i = shgeti(interp._root_env.env, "a");
    printf("i = %d, a = %lld\n", i, interp._root_env.env[i].value.u.i);
    i = shgeti(interp._root_env.env, "b");
    printf("i = %d, b = %lld\n", i, interp._root_env.env[i].value.u.i);
    i = shgeti(interp._root_env.env, "c");
    printf("i = %d, c = %lld\n", i, interp._root_env.env[i].value.u.i);
    i = shgeti(interp._root_env.env, "arr");
    printf("i = %d, arr = %p\n", i, interp._root_env.env[i].value.u.arr);
    for (uint64_t j = 0; j < arrlenu(interp._root_env.env[i].value.u.arr);
         j++) {
        printf("arr[%llu] = %lld\n", j,
               interp._root_env.env[i].value.u.arr[j].u.i);
    }

    parser_deinit(&parser);
    lexer_deinit(&lexer);

    return 0;
}
