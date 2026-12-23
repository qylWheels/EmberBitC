#include "interpreter.h"
#include "parser.h"
#include "types.h"

#include "stb_ds.h"

#include <stdint.h>
#include <stdlib.h>

struct interpreter_value {
    struct type type;
    union {
        int i;
    } u;
};

struct interpreter_env {
    struct interpreter_env *parent;
    struct interpreter_env *children;
    struct {
        const char *key;
        struct interpreter_value value;
    } env;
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

struct interpreter_error interpreter_run(struct interpreter *interp) {
    struct interpreter_error err;
    for (uint64_t i = 0; i < arrlenu(*interp->_top_defs); i++) {
        err = interpreter_eval_top_def(interp, &((*interp->_top_defs)[i]));
        if (err.kind != INTERPRETER_ERR_OK) {
            return err;
        }
    }
    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

static struct interpreter_error
interpreter_eval_top_def(struct interpreter *interp, struct top_def *top_def) {
    struct interpreter_error err;
    switch (top_def->type) {
        case TOP_DEF_STMT: {
            err = interpreter_eval_stmt(interp, &top_def->u.stmt);
            break;
        }
        default: {
            abort();
            break;
        }
    }
    return err;
}

static struct interpreter_error
interpreter_eval_stmt(struct interpreter *interp, struct stmt *stmt) {}

static struct interpreter_error
interpreter_eval_expr(struct interpreter *interp, struct expr *expr) {}
