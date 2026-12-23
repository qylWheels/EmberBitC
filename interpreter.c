#include "interpreter.h"
#include "parser.h"
#include "types.h"

struct interpreter_value {
    struct type type;
    union {
        int i;
    } u;
};

static struct interpreter_error
interpreter_eval_top_def(struct interpreter *interp, struct top_def *top_def);
static struct interpreter_error
interpreter_eval_stmt(struct interpreter *interp, struct stmt *stmt);
static struct interpreter_error
interpreter_eval_expr(struct interpreter *interp, struct expr *expr);

struct interpreter_error interpreter_init(struct interpreter *interp,
                                          struct top_def **top_defs) {
    interp->_top_defs = top_defs;
    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

struct interpreter_error interpreter_deinit(struct interpreter *interp) {
    interp->_top_defs = NULL;
    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

struct interpreter_error interpreter_run(struct interpreter *interp) {}

static struct interpreter_error
interpreter_eval_top_def(struct interpreter *interp, struct top_def *top_def) {}

static struct interpreter_error
interpreter_eval_stmt(struct interpreter *interp, struct stmt *stmt) {}

static struct interpreter_error
interpreter_eval_expr(struct interpreter *interp, struct expr *expr) {}
