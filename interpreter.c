#include "interpreter.h"
#include "builtins.h"
#include "parser.h"
#include "types.h"
#include "utils.h"

#include "stb_ds.h"

#include <stdint.h>
#include <stdlib.h>

const int CHECK_GC_THRESHOLD_EVERY_N_STMTS = 4;
const int GC_VALUE_INC_COUNT_THRESHOLD = 256;
const double GC_VALUE_INC_RATIO_THRESHOLD = 0.5;

static struct interpreter_error
interpreter_eval_top_def(struct interpreter *interp, struct top_def *top_def,
                         struct _interpreter_env *env);
static struct interpreter_error interpreter_eval_func(
    struct interpreter *interp, struct _interpreter_value *func,
    struct _interpreter_env *env, struct _interpreter_value ***args,
    struct _interpreter_value **result);
static struct interpreter_error
interpreter_eval_stmt(struct interpreter *interp, struct stmt *stmt,
                      struct _interpreter_env *env, bool *ret,
                      struct _interpreter_value **retval);
static struct interpreter_error
interpreter_eval_expr(struct interpreter *interp, struct expr *expr,
                      struct _interpreter_env *env,
                      struct _interpreter_value **result);

/* Initialize builtin classes and functions. */
/* Must be called in interpreter_init(). */
static void interpreter_init_builtins(struct interpreter *interp) {
    /* Initialize Str class. */
    struct _interpreter_value *str_class = objpool_get(&interp->_value_pool);
    str_class->type = (struct type){.type = TYPE_CLASS};
    str_class->fields = NULL;

    /* Initialize Str class methods. */
    struct _interpreter_value *str_to_lowercase_method =
        objpool_get(&interp->_value_pool);
    str_to_lowercase_method->type = (struct type){.type = TYPE_C_FUNC};
    str_to_lowercase_method->fields = NULL;
    str_to_lowercase_method->u.cfunc = str_to_lowercase;
    shput(str_class->fields, "to_lowercase", str_to_lowercase_method);
    struct _interpreter_value *str_to_uppercase_method =
        objpool_get(&interp->_value_pool);
    str_to_uppercase_method->type = (struct type){.type = TYPE_C_FUNC};
    str_to_uppercase_method->fields = NULL;
    str_to_uppercase_method->u.cfunc = str_to_uppercase;
    shput(str_class->fields, "to_uppercase", str_to_uppercase_method);

    /* Add Str class to root environment. */
    shput(interp->_root_env.env, "Str", str_class);

    return;
}

/* Clone. */
static struct _interpreter_value *
interpreter_clone_value(struct interpreter *interp,
                        struct _interpreter_value *value) {
    /* Clone common fields. */
    struct _interpreter_value *cloned_value = objpool_get(&interp->_value_pool);
    cloned_value->type = value->type;
    cloned_value->fields = NULL;
    for (uint64_t i = 0; i < shlenu(value->fields); i++) {
        shput(cloned_value->fields, value->fields[i].key,
              interpreter_clone_value(interp, value->fields[i].value));
    }

    switch (value->type.type) {
        case TYPE_NIL:
        case TYPE_OBJECT: {
            return cloned_value;
        }
        case TYPE_BOOL:
        case TYPE_INT: {
            cloned_value->u = value->u;
            return cloned_value;
        }
        case TYPE_STR: {
            unimplemented();
            break;
        }
        case TYPE_ARRAY: {
            cloned_value->u.arr = NULL;
            for (uint64_t i = 0; i < arrlenu(value->u.arr); i++) {
                arrput(cloned_value->u.arr,
                       interpreter_clone_value(interp, value->u.arr[i]));
            }
            return cloned_value;
        }
        case TYPE_FUNC: {
            cloned_value->u.func.params = value->u.func.params;
            cloned_value->u.func.stmts = value->u.func.stmts;
            return cloned_value;
        }
        case TYPE_CLASS: {
            cloned_value->u = value->u;
            return cloned_value;
        }
        case TYPE_C_FUNC: {
            cloned_value->u = value->u;
            return cloned_value;
        }
        default: {
            unreachable();
        }
    }
}

static void interpreter_print_value(const struct _interpreter_value *value) {
    switch (value->type.type) {
        case TYPE_NIL: {
            printf("<nil>");
            break;
        }
        case TYPE_BOOL: {
            printf("%s", value->u.b ? "true" : "false");
            break;
        }
        case TYPE_INT: {
            printf("%lld", value->u.i);
            break;
        }
        case TYPE_STR: {
            printf("%s", value->u.s);
            break;
        }
        case TYPE_ARRAY: {
            printf("[");
            for (uint64_t i = 0; i < arrlenu(value->u.arr); i++) {
                interpreter_print_value(value->u.arr[i]);
                if (i < arrlenu(value->u.arr) - 1) {
                    printf(", ");
                }
            }
            printf("]");
            break;
        }
        case TYPE_FUNC: {
            printf("<function at %p>", (void *)value);
            break;
        }
        case TYPE_CLASS: {
            printf("<class at %p>", (void *)value);
            break;
        }
        case TYPE_OBJECT: {
            printf("<object at %p>", (void *)value);
            break;
        }
        case TYPE_C_FUNC: {
            printf("<builtin function>");
            break;
        }
        default: {
            unreachable();
        }
    }
    return;
}

/* Find value along the parent chain. */
static struct _interpreter_value *
interpreter_find_value(struct _interpreter_env *env, const char *id) {
    /* Find value in current env. */
    for (uint64_t i = 0; i < shlenu(env->env); i++) {
        if (strcmp(env->env[i].key, id) == 0) {
            return env->env[i].value;
        }
    }

    /* Find value in parent env. */
    if (env->parent != NULL) {
        return interpreter_find_value(env->parent, id);
    }

    return NULL;
}

struct active_obj {
    struct _interpreter_value *key;
    bool value; /* Make no sense. */
};

static void interpreter_gc_mark_obj(struct _interpreter_value *obj,
                                    struct active_obj **active_objs) {
    /* Mark obj itself as active. */
    hmput(*active_objs, obj, true);

    /* Mark fields of obj as active. */
    for (uint64_t i = 0; i < shlenu(obj->fields); i++) {
        interpreter_gc_mark_obj(obj->fields[i].value, active_objs);
    }

    /* Mark children of obj as active recursively. */
    switch (obj->type.type) {
        case TYPE_NIL:
        case TYPE_BOOL:
        case TYPE_INT:
        case TYPE_STR:
        case TYPE_FUNC:
        case TYPE_CLASS:
        case TYPE_OBJECT:
        case TYPE_C_FUNC: {
            /* These types have no children values. */
            break;
        }
        case TYPE_ARRAY: {
            for (uint64_t i = 0; i < arrlenu(obj->u.arr); i++) {
                interpreter_gc_mark_obj(obj->u.arr[i], active_objs);
            }

            break;
        }
        default: {
            unimplemented();
            break;
        }
    }
}

static void interpreter_gc_collect_all_objs(const void *obj, void *ctx) {
    struct _interpreter_value ***all_objs = ctx;
    arrput(*all_objs, (struct _interpreter_value *)obj);
    return;
}

/* Garbage collect.
 * We only need to mark all objects in active environments(active environment:
 * environment which in chain that start from current environment to root
 * environment, tracked by parent pointer) as active. Because environments which
 * not in this chain will never be used in future. */
static struct interpreter_error
interpreter_gc(struct interpreter *interp, struct _interpreter_env *active_env,
               size_t *obj_count_before, size_t *obj_count_after) {
    /* Count objects before gc. */
    *obj_count_before = objpool_count(&interp->_value_pool);

    /* Active objects. */
    struct active_obj *active_objs = NULL;

    /* Mark all objects in active environments as active. */
    while (active_env != NULL) {
        /* Add active object of current env to active_objs. */
        for (uint64_t i = 0; i < shlenu(active_env->env); i++) {
            interpreter_gc_mark_obj(active_env->env[i].value, &active_objs);
        }

        active_env = active_env->parent;
    }

    /* Collect all objects. */
    struct _interpreter_value **all_objs = NULL;
    objpool_foreach(&interp->_value_pool, interpreter_gc_collect_all_objs,
                    &all_objs);

    /* Free object which not in active set. */
    for (uint64_t i = 0; i < arrlenu(all_objs); i++) {
        if (hmgetp_null(active_objs, all_objs[i]) == NULL) {
            objpool_put(&interp->_value_pool, all_objs[i]);
        }
    }

    /* Free all objects array. */
    arrfree(all_objs);

    /* Free active set. */
    hmfree(active_objs);

    /* Count objects after gc. */
    *obj_count_after = objpool_count(&interp->_value_pool);

    /* FIXME: DEBUG PRINT. */
    printf("GC: %llu -> %llu\n", *obj_count_before, *obj_count_after);

    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

void interpreter_print_error_msg(const struct interpreter_error *err) {
    switch (err->kind) {
        case INTERPRETER_ERR_TYPE: {
            fprintf(stderr, "Interpreter type error: %s\n", err->u.type_msg);
            break;
        }
        case INTERPRETER_ERR_UNBOUNDED: {
            fprintf(stderr, "Interpreter error: unbounded variable %s\n",
                    err->u.unbounded_id);
            break;
        }
        case INTERPRETER_ERR_RETURN: {
            fprintf(stderr, "Interpreter return error: %s\n",
                    err->u.return_msg);
            break;
        }
        case INTERPRETER_ERR_INDEX: {
            fprintf(stderr, "Interpreter error: %s\n", err->u.index_msg);
            break;
        }
        case INTERPRETER_ERR_FIELD: {
            fprintf(stderr, "Interpreter field error: %s\n", err->u.field_msg);
            break;
        }
        case INTERPRETER_ERR_INVALID_ASSIGNMENT: {
            fprintf(stderr, "Interpreter invalid assignment error: %s\n",
                    err->u.invalid_assignment_msg);
            break;
        }
        case INTERPRETER_ERR_INVALID_ARGUMENT: {
            fprintf(stderr, "Interpreter invalid argument error: %s\n",
                    err->u.invalid_arg_msg);
            break;
        }
        case INTERPRETER_ERR_OK: {
            break;
        }
        default: {
            unreachable();
        }
    }
}

struct interpreter_error interpreter_init(struct interpreter *interp,
                                          struct top_def **top_defs) {
    interp->_top_defs = top_defs;
    interp->_root_env = (struct _interpreter_env){
        .parent = NULL, .children = NULL, .env = NULL};
    objpool_init(&interp->_value_pool, sizeof(struct _interpreter_value));
    strpool_init(&interp->_str_pool);
    interp->value_count_after_last_gc = objpool_count(&interp->_value_pool);
    interp->gc_counter = 0;

    /* Initialize builtins. */
    interpreter_init_builtins(interp);

    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

struct interpreter_error interpreter_deinit(struct interpreter *interp) {
    /* Free builtin-in field names. */
    for (size_t i = 0; i < hmlenu(interp->_builtin_field_names); i++) {
        arrfree(interp->_builtin_field_names[i].value);
    }
    hmfree(interp->_builtin_field_names);

    strpool_deinit(&interp->_str_pool);
    objpool_deinit(&interp->_value_pool);
    interp->_top_defs = NULL;
    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

struct interpreter_error interpreter_run(struct interpreter *interp) {
    struct interpreter_error err;
    for (uint64_t i = 0; i < arrlenu(*interp->_top_defs); i++) {
        err = interpreter_eval_top_def(interp, &((*interp->_top_defs)[i]),
                                       &interp->_root_env);
        if (err.kind != INTERPRETER_ERR_OK) {
            return err;
        }
    }
    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

static struct interpreter_error
interpreter_eval_top_def(struct interpreter *interp, struct top_def *top_def,
                         struct _interpreter_env *env) {
    struct interpreter_error err;
    switch (top_def->type) {
        case TOP_DEF_STMT: {
            bool ret = false;
            struct _interpreter_value *retval;
            err = interpreter_eval_stmt(interp, &top_def->u.stmt, env, &ret,
                                        &retval);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }
            if (ret) {
                return (struct interpreter_error){
                    .kind = INTERPRETER_ERR_RETURN,
                    .u.return_msg = "cannot return from top level"};
            }
            break;
        }
        default: {
            unimplemented();
            break;
        }
    }
    return err;
}

/* Unlike other interpreter_eval_*** functions, this function accepts func as an
 * _interpreter_value instead of top_def. Because there may be pre-works before
 * calling function, such as adding object itself into the first argument. */
static struct interpreter_error interpreter_eval_func(
    struct interpreter *interp, struct _interpreter_value *func,
    struct _interpreter_env *env, struct _interpreter_value ***args,
    struct _interpreter_value **result) {
    struct interpreter_error err;

    /* Check if func is function. */
    if (func->type.type != TYPE_FUNC) {
        return (struct interpreter_error){.kind = INTERPRETER_ERR_TYPE,
                                          .u.type_msg = "function expected"};
    }

    /* Check argument count. */
    if (arrlenu(*args) != arrlenu(*func->u.func.params)) {
        return (struct interpreter_error){.kind = INTERPRETER_ERR_TYPE,
                                          .u.type_msg =
                                              "argument count does not match"};
    }

    /* Create a child environment. */
    struct _interpreter_env child_env = {
        .parent = env, .children = NULL, .env = NULL};
    for (size_t i = 0; i < arrlenu(*args); i++) {
        shput(child_env.env, (*func->u.func.params)[i], (*args)[i]);
    }
    arrpush(env->children, child_env);

    /* Evaluate function body in child environment. */
    bool ret = false;
    for (size_t i = 0; i < arrlenu(*func->u.func.stmts); i++) {
        err = interpreter_eval_stmt(interp, &((*func->u.func.stmts)[i]),
                                    &child_env, &ret, result);
        if (err.kind != INTERPRETER_ERR_OK) {
            return err;
        }
        if (ret) {
            break;
        }
    }

    /* If no return statement, set result to nil. */
    if (!ret) {
        *result = objpool_get(&interp->_value_pool);
        (*result)->type = (struct type){.type = TYPE_NIL};
    }

    /* Remove child environment from parent env. */
    arrpop(env->children);

    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

/* ret: must be initialized by caller and only be set to true if stmt is return
 * stmt. */
static struct interpreter_error
interpreter_eval_stmt(struct interpreter *interp, struct stmt *stmt,
                      struct _interpreter_env *env, bool *ret,
                      struct _interpreter_value **retval) {
    struct interpreter_error err;

    /* Only check if needs gc if env is the root environment. Otherwise gc will
     * free temporary values such as lhs_result in EXPR_INFIX during expression
     * evaluation process, which may cause incorrect behaviors such as dangling
     * pointers. */
    if (env == &interp->_root_env &&
        interp->gc_counter >= CHECK_GC_THRESHOLD_EVERY_N_STMTS) {
        /* Check if needs gc. */
        size_t curr_value_cnt = objpool_count(&interp->_value_pool);
        size_t inc_val_cnt = curr_value_cnt - interp->value_count_after_last_gc;
        double inc_val_ratio =
            interp->value_count_after_last_gc == 0
                ? GC_VALUE_INC_RATIO_THRESHOLD
                : (double)inc_val_cnt /
                      (double)interp->value_count_after_last_gc;
        if (inc_val_cnt >= GC_VALUE_INC_COUNT_THRESHOLD &&
            inc_val_ratio >= GC_VALUE_INC_RATIO_THRESHOLD) {
            size_t before, after;
            err = interpreter_gc(interp, env, &before, &after);
            if (err.kind != INTERPRETER_ERR_OK) {
                panic("Failed to gc");
            }
            interp->value_count_after_last_gc = after;
        }

        /* Reset gc counter. */
        interp->gc_counter = 0;
    }

    /* Whenever stmt returns an error or a value, increment gc counter. */
    interp->gc_counter++;

    switch (stmt->kind) {
        case STMT_ASSIGN: {
            /* Evaluate rhs. */
            struct _interpreter_value *rhs_val;
            err = interpreter_eval_expr(interp, &stmt->u.assign.rhs, env,
                                        &rhs_val);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }

            switch (stmt->u.assign.lhs.kind) {
                case EXPR_ID: {
                    /* If lhs is identifier and it is not found in env, create
                     * one. */
                    struct _interpreter_value *lhs_val =
                        interpreter_find_value(env, stmt->u.assign.lhs.u.id);
                    if (lhs_val == NULL) {
                        lhs_val = objpool_get(&interp->_value_pool);
                    }

                    /* If the binding already exists, update it. */
                    shput(env->env, stmt->u.assign.lhs.u.id, rhs_val);

                    break;
                }
                case EXPR_INFIX: {
                    if (stmt->u.assign.lhs.u.infix.op != INFIX_OP_GET_MEMBER) {
                        return (struct interpreter_error){
                            .kind = INTERPRETER_ERR_INVALID_ASSIGNMENT,
                            .u.invalid_assignment_msg =
                                "Infix operator is not supported"};
                    };

                    /* Evaluate lhs of infix expression. */
                    struct _interpreter_value *infix_lhs_val;
                    err = interpreter_eval_expr(interp,
                                                stmt->u.assign.lhs.u.infix.lhs,
                                                env, &infix_lhs_val);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        return err;
                    }
                    if (infix_lhs_val->type.type != TYPE_OBJECT) {
                        return (struct interpreter_error){
                            .kind = INTERPRETER_ERR_INVALID_ASSIGNMENT,
                            .u.invalid_assignment_msg =
                                "Lhs of infix expression must be an object"};
                    }

                    /* Rhs of index expression must be an identifier. */
                    if (stmt->u.assign.lhs.u.infix.rhs->kind != EXPR_ID) {
                        return (struct interpreter_error){
                            .kind = INTERPRETER_ERR_INVALID_ASSIGNMENT,
                            .u.invalid_assignment_msg =
                                "Rhs of index expression must be an "
                                "identifier"};
                    }

                    /* Find field index. */
                    int64_t field_idx =
                        shgeti(infix_lhs_val->fields,
                               stmt->u.assign.lhs.u.infix.rhs->u.id);
                    if (field_idx == -1) {
                        return (struct interpreter_error){
                            .kind = INTERPRETER_ERR_FIELD,
                            .u.field_msg = "Field not found"};
                    }

                    /* Assign value to field. */
                    infix_lhs_val->fields[field_idx].value = rhs_val;

                    break;
                }
                case EXPR_SUFFIX: {
                    if (stmt->u.assign.lhs.u.suffix.op != SUFFIX_OP_INDEX) {
                        return (struct interpreter_error){
                            .kind = INTERPRETER_ERR_INVALID_ASSIGNMENT,
                            .u.invalid_assignment_msg =
                                "Suffix operator is not supported"};
                    };

                    /* Evaluate base of index expression. */
                    struct _interpreter_value *index_base_val;
                    err = interpreter_eval_expr(interp,
                                                stmt->u.assign.lhs.u.suffix.e,
                                                env, &index_base_val);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        return err;
                    }

                    /* Evaluate index of index expression. */
                    struct _interpreter_value *index_val;
                    err = interpreter_eval_expr(
                        interp, stmt->u.assign.lhs.u.suffix.u.index, env,
                        &index_val);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        return err;
                    }

                    /* Step 1: try to assign value to array element. */
                    if (index_base_val->type.type != TYPE_ARRAY) {
                        goto cleanup_assign_arr_elem;
                    }
                    if (index_val->type.type != TYPE_INT) {
                        goto cleanup_assign_arr_elem;
                    }
                    index_base_val->u.arr[index_val->u.i] = rhs_val;
                    break;

                cleanup_assign_arr_elem: /* Void. */

                    /* Step 2: try to call __setitem__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get __setitem__ method. */
                    int64_t setitem_method_idx =
                        shgeti(index_base_val->fields, "__setitem__");
                    if (setitem_method_idx == -1) {
                        goto cleanup_assign_setitem;
                    }
                    /* Add base value to first argument. */
                    arrput(args, index_base_val);
                    /* Add index to second argument. */
                    arrput(args, index_val);
                    /* Add rhs to third argument. */
                    arrput(args, rhs_val);
                    /* Call. */
                    struct _interpreter_value *result; /* We'll ignore this. */
                    err = interpreter_eval_func(
                        interp,
                        index_base_val->fields[setitem_method_idx].value, env,
                        &args, &result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_assign_setitem;
                    }
                    break;

                cleanup_assign_setitem:
                    arrfree(args);
                    return (struct interpreter_error){
                        .kind = INTERPRETER_ERR_INVALID_ASSIGNMENT,
                        .u.invalid_assignment_msg =
                            "Failed to assign value to index expression"};
                    break;
                }
                default: {
                    unimplemented();
                    break;
                }
            }

            break;
        }
        case STMT_EXPR: {
            /* Evaluate expression. */
            struct _interpreter_value *result;
            err = interpreter_eval_expr(interp, &stmt->u.expr.e, env, &result);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }

            break;
        }
        case STMT_PRINT: {
            /* Evaluate expression. */
            struct _interpreter_value *result;
            err = interpreter_eval_expr(interp, &stmt->u.print.e, env, &result);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }

            /* Print result. */
            interpreter_print_value(result);
            printf("\n");

            break;
        }
        case STMT_RETURN: {
            /* Evaluate but not clone expression. */
            struct _interpreter_value *result;
            err = interpreter_eval_expr(interp, &stmt->u.ret, env, &result);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }

            /* Set return value. */
            *ret = true;
            *retval = result;

            break;
        }
        case STMT_WHILE: {
            while (true) {
                /* Evaluate guard expression. */
                struct _interpreter_value *guard_result;
                err = interpreter_eval_expr(interp, &stmt->u.while_.guard, env,
                                            &guard_result);
                if (err.kind != INTERPRETER_ERR_OK) {
                    return err;
                }
                if (guard_result->type.type != TYPE_BOOL) {
                    return (struct interpreter_error){
                        .kind = INTERPRETER_ERR_TYPE,
                        .u.type_msg = "while guard must be bool"};
                }
                if (!guard_result->u.b) {
                    break;
                }

                /* Evaluate statement block. */
                /* XXX: We won't create child environment in while
                 * statement. */
                for (size_t i = 0; i < arrlenu(stmt->u.while_.body); i++) {
                    err = interpreter_eval_stmt(interp, &stmt->u.while_.body[i],
                                                env, ret, retval);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        return err;
                    }
                    if (*ret) {
                        break;
                    }
                }

                /* Return if return statement is met. */
                if (*ret) {
                    break;
                }
            }

            break;
        }
        case STMT_IF: {
            /* XXX: We won't create child environment in if statement. */

            /* Evaluate if-guard expression. */
            struct _interpreter_value *if_guard_result;
            err = interpreter_eval_expr(interp, &stmt->u.if_.guard, env,
                                        &if_guard_result);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }
            if (if_guard_result->type.type != TYPE_BOOL) {
                return (struct interpreter_error){.kind = INTERPRETER_ERR_TYPE,
                                                  .u.type_msg =
                                                      "if guard must be bool"};
            }
            if (if_guard_result->u.b) {
                /* Evaluate then-body. */
                for (size_t i = 0; i < arrlenu(stmt->u.if_.then_body); i++) {
                    err = interpreter_eval_stmt(
                        interp, &stmt->u.if_.then_body[i], env, ret, retval);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        return err;
                    }
                    if (*ret) {
                        break;
                    }
                }

                break;
            }

            /* Evaluate elifs. */
            bool executed = false;
            for (size_t i = 0; i < arrlenu(stmt->u.if_.elifs); i++) {
                /* Evaluate elif-guard expression. */
                struct _interpreter_value *elif_guard_result;
                err = interpreter_eval_expr(interp, &stmt->u.if_.elifs[i].guard,
                                            env, &elif_guard_result);
                if (err.kind != INTERPRETER_ERR_OK) {
                    return err;
                }
                if (elif_guard_result->type.type != TYPE_BOOL) {
                    return (struct interpreter_error){
                        .kind = INTERPRETER_ERR_TYPE,
                        .u.type_msg = "elif guard must be bool"};
                }
                if (!elif_guard_result->u.b) {
                    continue;
                }

                /* Evaluate elif-body. */
                for (size_t j = 0; j < arrlenu(stmt->u.if_.elifs[i].body);
                     j++) {
                    err = interpreter_eval_stmt(interp,
                                                &stmt->u.if_.elifs[i].body[j],
                                                env, ret, retval);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        return err;
                    }
                    if (*ret) {
                        break;
                    }
                }
                executed = true;

                break;
            }
            if (executed) {
                break;
            }

            /* Evaluate else-body. */
            for (size_t i = 0; i < arrlenu(stmt->u.if_.else_body); i++) {
                err = interpreter_eval_stmt(interp, &stmt->u.if_.else_body[i],
                                            env, ret, retval);
                if (err.kind != INTERPRETER_ERR_OK) {
                    return err;
                }
                if (*ret) {
                    break;
                }
            }

            break;
        }
        case STMT_GC: {
            size_t before, after;
            err = interpreter_gc(interp, env, &before, &after);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }

            /* Print information about gc. */
            printf("Object count before: %llu -[GC]-> after: %llu\n", before,
                   after);

            break;
        }
        default: {
            unimplemented();
            break;
        }
    }

    return err;
}

static struct interpreter_error
interpreter_eval_expr(struct interpreter *interp, struct expr *expr,
                      struct _interpreter_env *env,
                      struct _interpreter_value **result) {
    struct interpreter_error err;

    /* Initialize result. */
    *result = objpool_get(&interp->_value_pool);
    (*result)->fields = NULL;

    switch (expr->kind) {
        case EXPR_NIL: {
            (*result)->type = (struct type){.type = TYPE_NIL};
            break;
        }
        case EXPR_INT_LIT: {
            (*result)->type = (struct type){.type = TYPE_INT};
            (*result)->u.i = expr->u.i;
            break;
        }
        case EXPR_STR_LIT: {
            (*result)->type = (struct type){.type = TYPE_STR};

            /* Set class to Str. */
            (*result)->fields = NULL;
            struct _interpreter_value *str_class =
                interpreter_find_value(env, "Str");
            if (str_class == NULL) {
                unreachable();
            }
            shput((*result)->fields, "__class__", str_class);

            /* Set methods. */
            struct _interpreter_value *str_to_uppercase_method =
                objpool_get(&interp->_value_pool);
            str_to_uppercase_method->type = (struct type){.type = TYPE_C_FUNC};
            str_to_uppercase_method->fields = NULL;
            str_to_uppercase_method->u.cfunc = str_to_uppercase;
            shput((*result)->fields, "to_uppercase", str_to_uppercase_method);
            struct _interpreter_value *str_to_lowercase_method =
                objpool_get(&interp->_value_pool);
            str_to_lowercase_method->type = (struct type){.type = TYPE_C_FUNC};
            str_to_lowercase_method->fields = NULL;
            str_to_lowercase_method->u.cfunc = str_to_lowercase;
            shput((*result)->fields, "to_lowercase", str_to_lowercase_method);

            /* Set value. */
            (*result)->u.s = expr->u.str;

            break;
        }
        case EXPR_ID: {
            /* Look up identifier in environment chain. */
            struct _interpreter_value *id_result =
                interpreter_find_value(env, expr->u.id);
            if (id_result == NULL) {
                return (struct interpreter_error){.kind =
                                                      INTERPRETER_ERR_UNBOUNDED,
                                                  .u.unbounded_id = expr->u.id};
            }

            /* Do not clone value. This should be done in related
             * statements. */
            *result = id_result;

            break;
        }
        case EXPR_ARRAY: {
            (*result)->type = (struct type){.type = TYPE_ARRAY};
            (*result)->u.arr = NULL;

            /* Evaluate array elements. */
            for (uint64_t i = 0; i < arrlenu(expr->u.arr_elems); i++) {
                struct _interpreter_value *elem_result;
                err = interpreter_eval_expr(interp, &expr->u.arr_elems[i], env,
                                            &elem_result);
                if (err.kind != INTERPRETER_ERR_OK) {
                    return err;
                }
                arrput((*result)->u.arr, elem_result);
            }

            break;
        }
        case EXPR_INFIX: {
            /* Evaluate lhs. */
            struct _interpreter_value *lhs_result;
            err = interpreter_eval_expr(interp, expr->u.infix.lhs, env,
                                        &lhs_result);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }

            /* Evaluate rhs. Field access doesn't need this step. */
            struct _interpreter_value *rhs_result;
            if (expr->u.infix.op != INFIX_OP_GET_MEMBER) {
                err = interpreter_eval_expr(interp, expr->u.infix.rhs, env,
                                            &rhs_result);
                if (err.kind != INTERPRETER_ERR_OK) {
                    return err;
                }
            }

            int op = expr->u.infix.op;

            /* Check type according to operator. */
            /* TODO: Do not check int or bool because magic methods can
             * handle other types, such as __eq__, __lt__, etc. */
            bool is_int_op = (op == INFIX_OP_NOT_EQUAL);
            bool is_bool_op = (op == INFIX_OP_AND || op == INFIX_OP_OR);
            if (is_int_op && (lhs_result->type.type != TYPE_INT ||
                              rhs_result->type.type != TYPE_INT)) {
                return (struct interpreter_error){
                    .kind = INTERPRETER_ERR_TYPE,
                    .u.type_msg = "lhs and rhs must both have int type"};
            }
            if (is_bool_op && (lhs_result->type.type != TYPE_BOOL ||
                               rhs_result->type.type != TYPE_BOOL)) {
                return (struct interpreter_error){
                    .kind = INTERPRETER_ERR_TYPE,
                    .u.type_msg = "lhs and rhs must both have bool type"};
            }

            switch (expr->u.infix.op) {
                case INFIX_OP_ADD: {
                    /* Step 1: try to add int directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_INT};
                        (*result)->u.i = lhs_result->u.i + rhs_result->u.i;
                        break;
                    }

                    /* Step 2: try to use lhs's __add__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __add__ method. */
                    int64_t lhs_add_method_idx =
                        shgeti(lhs_result->fields, "__add__");
                    if (lhs_add_method_idx == -1) {
                        goto cleanup_op_add_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_add_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_add_step2;
                    }
                    break;

                cleanup_op_add_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case INFIX_OP_SUB: {
                    /* Step 1: try to subtract int directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_INT};
                        (*result)->u.i = lhs_result->u.i - rhs_result->u.i;
                        break;
                    }

                    /* Step 2: try to use lhs's __sub__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __sub__ method. */
                    int64_t lhs_sub_method_idx =
                        shgeti(lhs_result->fields, "__sub__");
                    if (lhs_sub_method_idx == -1) {
                        goto cleanup_op_sub_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_sub_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_sub_step2;
                    }
                    break;

                cleanup_op_sub_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case INFIX_OP_MUL: {
                    /* Step 1: try to multiply int directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_INT};
                        (*result)->u.i = lhs_result->u.i * rhs_result->u.i;
                        break;
                    }

                    /* Step 2: try to use lhs's __mul__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __mul__ method. */
                    int64_t lhs_mul_method_idx =
                        shgeti(lhs_result->fields, "__mul__");
                    if (lhs_mul_method_idx == -1) {
                        goto cleanup_op_mul_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_mul_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_mul_step2;
                    }
                    break;

                cleanup_op_mul_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case INFIX_OP_DIV: {
                    /* Step 1: try to divide int directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_INT};
                        (*result)->u.i = lhs_result->u.i / rhs_result->u.i;
                        break;
                    }

                    /* Step 2: try to use lhs's __div__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __div__ method. */
                    int64_t lhs_div_method_idx =
                        shgeti(lhs_result->fields, "__div__");
                    if (lhs_div_method_idx == -1) {
                        goto cleanup_op_div_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_div_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_div_step2;
                    }
                    break;

                cleanup_op_div_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case INFIX_OP_LESS: {
                    /* Step 1: try to compare int directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_BOOL};
                        (*result)->u.b = lhs_result->u.i < rhs_result->u.i;
                        break;
                    }

                    /* Step 2: try to use lhs's __lt__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __lt__ method. */
                    int64_t lhs_lt_method_idx =
                        shgeti(lhs_result->fields, "__lt__");
                    if (lhs_lt_method_idx == -1) {
                        goto cleanup_op_lt_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_lt_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_lt_step2;
                    }
                    break;

                cleanup_op_lt_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case INFIX_OP_LESS_EQUAL: {
                    /* Step 1: try to compare int directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_BOOL};
                        (*result)->u.b = lhs_result->u.i <= rhs_result->u.i;
                        break;
                    }

                    /* Step 2: try to use lhs's __le__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __le__ method. */
                    int64_t lhs_le_method_idx =
                        shgeti(lhs_result->fields, "__le__");
                    if (lhs_le_method_idx == -1) {
                        goto cleanup_op_le_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_le_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_le_step2;
                    }
                    break;

                cleanup_op_le_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case INFIX_OP_EQUAL: {
                    /* Step 1: try to compare int and bool directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_BOOL};
                        (*result)->u.b = lhs_result->u.i == rhs_result->u.i;
                        break;
                    }
                    if (lhs_result->type.type == TYPE_BOOL &&
                        rhs_result->type.type == TYPE_BOOL) {
                        (*result)->type = (struct type){.type = TYPE_BOOL};
                        (*result)->u.b = lhs_result->u.b == rhs_result->u.b;
                        break;
                    }

                cleanup_op_eq_step1: /* Void. */

                    /* Step 2: try to use lhs's __eq__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __eq__ method. */
                    int64_t lhs_eq_method_idx =
                        shgeti(lhs_result->fields, "__eq__");
                    if (lhs_eq_method_idx == -1) {
                        goto cleanup_op_eq_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_eq_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_eq_step2;
                    }
                    /* Success, free arguments and break. */
                    arrfree(args);
                    break;

                cleanup_op_eq_step2:
                    arrfree(args);

                    /* Step 3: try to use rhs's __eq__ method. */
                    /* Get rhs's __eq__ method. */
                    int64_t rhs_eq_method_idx =
                        shgeti(rhs_result->fields, "__eq__");
                    if (rhs_eq_method_idx == -1) {
                        goto cleanup_op_eq_step3;
                    }
                    /* Add rhs to first argument. */
                    arrput(args, rhs_result);
                    /* Add lhs to second argument. */
                    arrput(args, lhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, rhs_result->fields[rhs_eq_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_eq_step3;
                    }
                    /* Success, free arguments and break. */
                    arrfree(args);
                    break;

                cleanup_op_eq_step3:
                    arrfree(args);

                    /* Step 4: compare address of lhs and rhs. */
                    (*result)->type = (struct type){.type = TYPE_BOOL};
                    (*result)->u.b = lhs_result == rhs_result;

                    break;
                }
                case INFIX_OP_GREATER_EQUAL: {
                    /* Step 1: try to compare int directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_BOOL};
                        (*result)->u.b = lhs_result->u.i >= rhs_result->u.i;
                        break;
                    }

                    /* Step 2: try to use lhs's __ge__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __ge__ method. */
                    int64_t lhs_ge_method_idx =
                        shgeti(lhs_result->fields, "__ge__");
                    if (lhs_ge_method_idx == -1) {
                        goto cleanup_op_ge_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_ge_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_ge_step2;
                    }
                    break;

                cleanup_op_ge_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case INFIX_OP_GREATER: {
                    /* Step 1: try to compare int directly. */
                    if (lhs_result->type.type == TYPE_INT &&
                        rhs_result->type.type == TYPE_INT) {
                        (*result)->type = (struct type){.type = TYPE_BOOL};
                        (*result)->u.b = lhs_result->u.i > rhs_result->u.i;
                        break;
                    }

                    /* Step 2: try to use lhs's __gt__ method. */
                    struct _interpreter_value **args = NULL;
                    /* Get lhs's __gt__ method. */
                    int64_t lhs_gt_method_idx =
                        shgeti(lhs_result->fields, "__gt__");
                    if (lhs_gt_method_idx == -1) {
                        goto cleanup_op_gt_step2;
                    }
                    /* Add lhs to first argument. */
                    arrput(args, lhs_result);
                    /* Add rhs to second argument. */
                    arrput(args, rhs_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, lhs_result->fields[lhs_gt_method_idx].value,
                        env, &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_gt_step2;
                    }
                    break;

                cleanup_op_gt_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case INFIX_OP_NOT_EQUAL: {
                    (*result)->type = (struct type){.type = TYPE_BOOL};
                    (*result)->u.b = lhs_result->u.i != rhs_result->u.i;
                    break;
                }
                case INFIX_OP_AND: {
                    (*result)->type = (struct type){.type = TYPE_BOOL};
                    (*result)->u.b = lhs_result->u.b && rhs_result->u.b;
                    break;
                }
                case INFIX_OP_OR: {
                    (*result)->type = (struct type){.type = TYPE_BOOL};
                    (*result)->u.b = lhs_result->u.b || rhs_result->u.b;
                    break;
                }
                case INFIX_OP_GET_MEMBER: {
                    /* Rhs must be a identifier. */
                    if (expr->u.infix.rhs->kind != EXPR_ID) {
                        return (struct interpreter_error){
                            .kind = INTERPRETER_ERR_FIELD,
                            .u.field_msg = "field must be an identifier"};
                    }

                    /* Find field. */
                    int idx =
                        shgeti(lhs_result->fields, expr->u.infix.rhs->u.id);
                    if (idx == -1) {
                        return (struct interpreter_error){
                            .kind = INTERPRETER_ERR_FIELD,
                            .u.field_msg = "field not found"};
                    }
                    struct _interpreter_value *field_result =
                        lhs_result->fields[idx].value;

                    /* Set result. Don't clone it. */
                    *result = field_result;

                    break;
                }
                default: {
                    unreachable();
                }
            }

            break;
        }
        case EXPR_SUFFIX: {
            /* Evaluate expression. */
            struct _interpreter_value *expr_val;
            err =
                interpreter_eval_expr(interp, expr->u.suffix.e, env, &expr_val);
            if (err.kind != INTERPRETER_ERR_OK) {
                return err;
            }

            switch (expr->u.suffix.op) {
                case SUFFIX_OP_INDEX: {
                    /* Evaluate index. */
                    struct _interpreter_value *index_result;
                    err = interpreter_eval_expr(interp, expr->u.suffix.u.index,
                                                env, &index_result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        return err;
                    }

                    /* Step 1: try to access array directly. */
                    /* Check base and index type. */
                    if (expr_val->type.type != TYPE_ARRAY ||
                        index_result->type.type != TYPE_INT) {
                        goto cleanup_op_index_step1;
                    }
                    /* Check index range. */
                    if (index_result->u.i < 0 ||
                        index_result->u.i >=
                            (int64_t)arrlenu(expr_val->u.arr)) {
                        return (struct interpreter_error){
                            .kind = INTERPRETER_ERR_INDEX,
                            .u.index_msg = "array index out of range"};
                    }
                    /* Get array element. Don't clone it. */
                    struct _interpreter_value *val =
                        expr_val->u.arr[index_result->u.i];
                    *result = val;
                    break;

                cleanup_op_index_step1: /* Void. */

                    /* Step 2: try to call __getitem__. */
                    struct _interpreter_value **args = NULL;
                    /* Get __getitem__ method. */
                    int64_t getitem_method_idx =
                        shgeti(expr_val->fields, "__getitem__");
                    if (getitem_method_idx == -1) {
                        goto cleanup_op_index_step2;
                    }
                    /* Add base to first argument. */
                    arrput(args, expr_val);
                    /* Add index to second argument. */
                    arrput(args, index_result);
                    /* Call. */
                    err = interpreter_eval_func(
                        interp, expr_val->fields[getitem_method_idx].value, env,
                        &args, result);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        goto cleanup_op_index_step2;
                    }
                    break;

                cleanup_op_index_step2:
                    arrfree(args);

                    /* TODO: Add fallback. */

                    break;
                }
                case SUFFIX_OP_CALL: {
                    /* Evaluate base. */
                    struct _interpreter_value *base_val;
                    err = interpreter_eval_expr(interp, expr->u.suffix.e, env,
                                                &base_val);
                    if (err.kind != INTERPRETER_ERR_OK) {
                        return err;
                    }

                    switch (base_val->type.type) {
                        case TYPE_FUNC: {
                            /* Evaluate arguments. */
                            struct _interpreter_value **args = NULL;
                            /* If is member access expression, add the
                             * object to first argument, but we won't clone
                             * it. */
                            if (expr->u.suffix.e->u.infix.op ==
                                INFIX_OP_GET_MEMBER) {
                                struct _interpreter_value *object_val;
                                err = interpreter_eval_expr(
                                    interp, expr->u.suffix.e->u.infix.lhs, env,
                                    &object_val);
                                if (err.kind != INTERPRETER_ERR_OK) {
                                    return err;
                                }
                                arrput(args, object_val);
                            }
                            /* Evaluate but not clone other arguments. */
                            for (uint64_t i = 0;
                                 i < arrlenu(expr->u.suffix.u.args); i++) {
                                struct _interpreter_value *arg;
                                err = interpreter_eval_expr(
                                    interp, &expr->u.suffix.u.args[i], env,
                                    &arg);
                                if (err.kind != INTERPRETER_ERR_OK) {
                                    arrfree(args);
                                    return err;
                                }
                                arrput(args, arg);
                            }

                            /* Call function. */
                            err = interpreter_eval_func(interp, base_val, env,
                                                        &args, result);
                            if (err.kind != INTERPRETER_ERR_OK) {
                                arrfree(args);
                                return err;
                            }

                            /* Free arguments. */
                            arrfree(args);

                            break;
                        }
                        case TYPE_CLASS: {
                            (*result)->type =
                                (struct type){.type = TYPE_OBJECT};
                            (*result)->fields = NULL;

                            /* Set magic fields. */
                            shput((*result)->fields, "__class__", base_val);

                            /* Set object fields to default values that user
                             * defined. */
                            for (size_t i = 0;
                                 i < shlenu(base_val->u.class.fields); i++) {
                                struct _interpreter_value *field_default_val;
                                err = interpreter_eval_expr(
                                    interp, base_val->u.class.fields[i].value,
                                    env, &field_default_val);
                                if (err.kind != INTERPRETER_ERR_OK) {
                                    shfree((*result)->fields);
                                    return err;
                                }
                                shput((*result)->fields,
                                      base_val->u.class.fields[i].key,
                                      field_default_val);
                            }

                            /* Call __init__ if exists. */
                            /* Evaluate arguments. */
                            struct _interpreter_value **args = NULL;
                            /* Add object to first argument. */
                            arrput(args, *result);
                            /* Evaluate other arguments. */
                            for (uint64_t i = 0;
                                 i < arrlenu(expr->u.suffix.u.args); i++) {
                                struct _interpreter_value *arg;
                                err = interpreter_eval_expr(
                                    interp, &expr->u.suffix.u.args[i], env,
                                    &arg);
                                if (err.kind != INTERPRETER_ERR_OK) {
                                    shfree((*result)->fields);
                                    arrfree(args);
                                    return err;
                                }
                                arrput(args, arg);
                            }
                            /* Get __init__ method. */
                            int64_t init_method_idx =
                                shgeti((*result)->fields, "__init__");
                            if (init_method_idx == -1) {
                                shfree((*result)->fields);
                                arrfree(args);
                                return err;
                            }
                            /* Call. */
                            /* Use init_result instead of result to store
                             * the result of __init__, because __init__
                             * returns nil but result need to be the object.
                             */
                            struct _interpreter_value *init_result;
                            err = interpreter_eval_func(
                                interp,
                                (*result)->fields[init_method_idx].value, env,
                                &args, &init_result);
                            if (err.kind != INTERPRETER_ERR_OK) {
                                shfree((*result)->fields);
                                arrfree(args);
                                return err;
                            }
                            /* Free arguments. */
                            arrfree(args);

                            break;
                        }
                        case TYPE_C_FUNC: {
                            /* Evaluate arguments. */
                            struct _interpreter_value **args = NULL;
                            /* If is member access expression, add the
                             * object to first argument. */
                            if (expr->u.suffix.e->u.infix.op ==
                                INFIX_OP_GET_MEMBER) {
                                struct _interpreter_value *self_val;
                                err = interpreter_eval_expr(
                                    interp, expr->u.suffix.e->u.infix.lhs, env,
                                    &self_val);
                                if (err.kind != INTERPRETER_ERR_OK) {
                                    return err;
                                }
                                arrput(args, self_val);
                            }
                            /* Evaluate other arguments. */
                            for (uint64_t i = 0;
                                 i < arrlenu(expr->u.suffix.u.args); i++) {
                                struct _interpreter_value *arg;
                                err = interpreter_eval_expr(
                                    interp, &expr->u.suffix.u.args[i], env,
                                    &arg);
                                if (err.kind != INTERPRETER_ERR_OK) {
                                    arrfree(args);
                                    return err;
                                }
                                arrput(args, arg);
                            }

                            /* Call. */
                            err = base_val->u.cfunc(interp, &args, result);
                            if (err.kind != INTERPRETER_ERR_OK) {
                                arrfree(args);
                                return err;
                            }

                            /* Free arguments. */
                            arrfree(args);

                            break;
                        }
                        default: {
                            struct _interpreter_value **args = NULL;
                            /* Get __call__ method. */
                            int64_t call_method_idx =
                                shgeti(base_val->fields, "__call__");
                            if (call_method_idx == -1) {
                                goto cleanup_op_call_step2;
                            }
                            /* Add object to first argument. */
                            arrput(args, base_val);
                            /* Evaluate other arguments. */
                            for (uint64_t i = 0;
                                 i < arrlenu(expr->u.suffix.u.args); i++) {
                                struct _interpreter_value *arg;
                                err = interpreter_eval_expr(
                                    interp, &expr->u.suffix.u.args[i], env,
                                    &arg);
                                if (err.kind != INTERPRETER_ERR_OK) {
                                    goto cleanup_op_call_step2;
                                }
                                arrput(args, arg);
                            }
                            /* Call. */
                            err = interpreter_eval_func(
                                interp, base_val->fields[call_method_idx].value,
                                env, &args, result);
                            if (err.kind != INTERPRETER_ERR_OK) {
                                goto cleanup_op_call_step2;
                            }
                            break;

                        cleanup_op_call_step2:
                            arrfree(args);

                            /* TODO: Add fallback. */

                            break;
                        }
                    }

                    break;
                }
            }

            break;
        }
        case EXPR_FUNC: {
            (*result)->type = (struct type){.type = TYPE_FUNC};
            (*result)->u.func.params = &expr->u.func.params;
            (*result)->u.func.stmts = &expr->u.func.stmts;

            break;
        }
        case EXPR_CLASS: {
            (*result)->type = (struct type){.type = TYPE_CLASS};
            (*result)->u.class.fields = NULL;

            /* Set class fields. */
            for (size_t i = 0; i < shlenu(expr->u.class_fields); i++) {
                shput((*result)->u.class.fields, expr->u.class_fields[i].key,
                      expr->u.class_fields[i].value);
            }

            break;
        }
        default: {
            unreachable("unknown expr kind: %d", expr->kind);
            break;
        }
    }

    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

struct interpreter_error interpreter_get_value_pool(struct interpreter *interp,
                                                    struct objpool **pool) {
    *pool = &interp->_value_pool;
    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}

struct interpreter_error interpreter_get_str_pool(struct interpreter *interp,
                                                  struct strpool **pool) {
    *pool = &interp->_str_pool;
    return (struct interpreter_error){.kind = INTERPRETER_ERR_OK};
}
