#include "interpreter.h"
#include "parser.h"
#include "types.h"

struct interpreter_value {
    struct type type;
    union {
        int i;
    } u;
};

struct interpreter_error interpreter_init(struct interpreter *interp,
                                          struct top_def *top_defs) {}

struct interpreter_error interpreter_deinit(struct interpreter *interp) {}

struct interpreter_error interpreter_run(struct interpreter *interp) {}
