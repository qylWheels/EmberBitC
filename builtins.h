#ifndef _EMBERBIT_BUILTINS_H_
#define _EMBERBIT_BUILTINS_H_

#include "interpreter.h"

/* Builtin functions for string. */
struct interpreter_error str_to_uppercase(struct interpreter *interp,
                                          struct _interpreter_value ***args,
                                          struct _interpreter_value **result);
struct interpreter_error str_to_lowercase(struct interpreter *interp,
                                          struct _interpreter_value ***args,
                                          struct _interpreter_value **result);

#endif /* _EMBERBIT_BUILTINS_H_ */
