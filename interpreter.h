#ifndef _EMBERBIT_INTERPRETER_H_
#define _EMBERBIT_INTERPRETER_H_

#include "parser.h"
#include "types.h"

#include <stdint.h>

struct interpreter;

enum interpreter_error_kind {
    INTERPRETER_ERR_OK,
    INTERPRETER_ERR_TYPE,
    INTERPRETER_ERR_UNBOUNDED,
    INTERPRETER_ERR_RETURN,
    INTERPRETER_ERR_INDEX,
    INTERPRETER_ERR_FIELD,
    INTERPRETER_ERR_INVALID_ASSIGNMENT,
    INTERPRETER_ERR_INVALID_ARGUMENT,
};

struct interpreter_error {
    enum interpreter_error_kind kind;
    union {
        const char *type_msg;
        const char *unbounded_id;
        const char *return_msg;
        const char *index_msg;
        const char *field_msg;
        const char *invalid_assignment_msg;
        const char *invalid_arg_msg;
    } u;
};

struct _interpreter_value {
    struct type type;
    /* Everything in EmberBit is an object. */
    struct {
        const char *key;                  /* Field name. */
        struct _interpreter_value *value; /* Field value. */
    } *fields;
    union {
        bool b;
        int64_t i;
        const char *s;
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
        /* args is a pointer to stb_arr of struct _interpreter_value *. */
        struct interpreter_error (*cfunc)(struct interpreter *interp,
                                          struct _interpreter_value ***args,
                                          struct _interpreter_value **result);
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

struct interpreter {
    struct top_def **_top_defs;
    struct _interpreter_env _root_env;
    struct objpool _value_pool;
    struct strpool _str_pool;
    /* Value count after last gc. */
    size_t value_count_after_last_gc;
    /* Counter for gc. */
    uint64_t gc_counter;

    /* Built-in field names for builtin types. */
    struct {
        struct type key;    /* Type. */
        const char **value; /* Field names. */
    } *_builtin_field_names;
};

/* Error reporting. */
void interpreter_print_error_msg(const struct interpreter_error *err);

struct interpreter_error interpreter_init(struct interpreter *interp,
                                          struct top_def **top_defs);
struct interpreter_error interpreter_deinit(struct interpreter *interp);
struct interpreter_error interpreter_run(struct interpreter *interp);
struct interpreter_error interpreter_get_value_pool(struct interpreter *interp,
                                                    struct objpool **pool);
struct interpreter_error interpreter_get_str_pool(struct interpreter *interp,
                                                  struct strpool **pool);

#endif /* _EMBERBIT_INTERPRETER_H_ */
