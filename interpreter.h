#ifndef _EMBERBIT_INTERPRETER_H_
#define _EMBERBIT_INTERPRETER_H_

#include "parser.h"
#include "types.h"

#include <stdint.h>

enum interpreter_error_kind {
    INTERPRETER_ERR_OK,
    INTERPRETER_ERR_TYPE,
    INTERPRETER_ERR_UNBOUNDED,
    INTERPRETER_ERR_RETURN,
    INTERPRETER_ERR_INDEX,
    INTERPRETER_ERR_FIELD,
};

struct interpreter_error {
    enum interpreter_error_kind kind;
    union {
        const char *type_msg;
        const char *unbounded_id;
        const char *return_msg;
        const char *index_msg;
        const char *field_msg;
    } u;
};

struct _interpreter_value {
    struct type type;
    union {
        bool b;
        int64_t i;
        struct _interpreter_value **arr;
        struct {
            const char ***params;
            struct stmt **stmts;
        } func;
        struct {
            struct {
                const char *key;
                struct expr *value;
            } *fields;
        } class;
        struct {
            struct {
                const char *key;                  /* Field name. */
                struct _interpreter_value *value; /* Field value. */
            } *fields;
        } object;
    } u;
};

struct _interpreter_env {
    struct _interpreter_env *parent;
    struct _interpreter_env *children;
    struct {
        const char *key;
        struct _interpreter_value *value;
    } *env;
};

// TODO: Add stack frame.
struct interpreter {
    struct top_def **_top_defs;
    struct _interpreter_env _root_env;
    struct objpool _value_pool;
    /* Value count after last gc. */
    size_t value_count_after_last_gc;
    /* Current value count. */
    size_t value_count_curr;
    /* Counter for gc. */
    uint64_t gc_counter;
};

/* Error reporting. */
void interpreter_print_error_msg(const struct interpreter_error *err);

struct interpreter_error interpreter_init(struct interpreter *interp,
                                          struct top_def **top_defs);
struct interpreter_error interpreter_deinit(struct interpreter *interp);
struct interpreter_error interpreter_run(struct interpreter *interp);

#endif /* _EMBERBIT_INTERPRETER_H_ */
