#ifndef _EMBERBIT_TYPES_H_
#define _EMBERBIT_TYPES_H_

enum type_kind {
    TYPE_TRIVIAL,
    TYPE_CONST_PTR,
    TYPE_VAR_PTR,
};
struct type {
    enum type_kind type;
    union {
        struct {
            const char *trivial_start, *trivial_end;
        } trivial;
        struct type *const_ptr;
        struct type *var_ptr;
    } u;
};

#endif /* _EMBERBIT_TYPES_H_ */
