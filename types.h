#ifndef _EMBERBIT_TYPES_H_
#define _EMBERBIT_TYPES_H_

enum type_kind {
    TYPE_NIL,
    TYPE_BOOL,
    TYPE_INT,
    TYPE_STR,
    TYPE_ARRAY,
    TYPE_FUNC,
    TYPE_CLASS,
    TYPE_OBJECT,
    TYPE_C_FUNC, /* Function in C. */
};
struct type {
    enum type_kind type;
};

#endif /* _EMBERBIT_TYPES_H_ */
