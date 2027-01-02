#include "builtins.h"
#include "stb_ds.h"
#include "utils.h"

#include <ctype.h>

struct interpreter_error str_to_uppercase(struct interpreter *interp,
                                          struct _interpreter_value ***args,
                                          struct _interpreter_value **result) {
    struct interpreter_error err;

    /* Check the number of arguments. */
    if (arrlenu(*args) != 1) {
        return (struct interpreter_error){
            .kind = INTERPRETER_ERR_INVALID_ARGUMENT,
            .u.invalid_arg_msg = "str_to_uppercase takes exactly 1 arguments",
        };
    }

    /* Check first argument is a string. */
    if ((*args)[0]->type.type != TYPE_STR) {
        return (struct interpreter_error){
            .kind = INTERPRETER_ERR_TYPE,
            .u.type_msg =
                "str_to_uppercase takes a string as the first argument",
        };
    }

    /* Allocate a new string from string pool. */
    struct strpool *str_pool;
    err = interpreter_get_str_pool(interp, &str_pool);
    if (err.kind != INTERPRETER_ERR_OK) {
        return err;
    }
    char *newstr = strpool_get2(str_pool, (*args)[0]->u.s);

    /* Convert to uppercase. */
    for (size_t i = 0; i < strlen(newstr); i++) {
        newstr[i] = toupper(newstr[i]);
    }

    /* Allocate a value from value pool. */
    struct objpool *value_pool;
    err = interpreter_get_value_pool(interp, &value_pool);
    if (err.kind != INTERPRETER_ERR_OK) {
        return err;
    }
    *result = objpool_get(value_pool);

    /* Set the value of the new string. */
    (*result)->type = (struct type){.type = TYPE_STR};
    (*result)->fields = NULL;
    (*result)->u.s = newstr;

    return (struct interpreter_error){
        .kind = INTERPRETER_ERR_OK,
    };
}

struct interpreter_error str_to_lowercase(struct interpreter *interp,
                                          struct _interpreter_value ***args,
                                          struct _interpreter_value **result) {
    struct interpreter_error err;

    /* Check the number of arguments. */
    if (arrlenu(*args) != 1) {
        return (struct interpreter_error){
            .kind = INTERPRETER_ERR_INVALID_ARGUMENT,
            .u.invalid_arg_msg = "str_to_lowercase takes exactly 1 arguments",
        };
    }

    /* Check first argument is a string. */
    if ((*args)[0]->type.type != TYPE_STR) {
        return (struct interpreter_error){
            .kind = INTERPRETER_ERR_TYPE,
            .u.type_msg =
                "str_to_lowercase takes a string as the first argument",
        };
    }

    /* Allocate a new string from string pool. */
    struct strpool *str_pool;
    err = interpreter_get_str_pool(interp, &str_pool);
    if (err.kind != INTERPRETER_ERR_OK) {
        return err;
    }
    char *newstr = strpool_get2(str_pool, (*args)[0]->u.s);

    /* Convert to lowercase. */
    for (size_t i = 0; i < strlen(newstr); i++) {
        newstr[i] = tolower(newstr[i]);
    }

    /* Allocate a value from value pool. */
    struct objpool *value_pool;
    err = interpreter_get_value_pool(interp, &value_pool);
    if (err.kind != INTERPRETER_ERR_OK) {
        return err;
    }
    *result = objpool_get(value_pool);

    /* Set the value of the new string. */
    (*result)->type = (struct type){.type = TYPE_STR};
    (*result)->fields = NULL;
    (*result)->u.s = newstr;

    return (struct interpreter_error){
        .kind = INTERPRETER_ERR_OK,
    };
}
