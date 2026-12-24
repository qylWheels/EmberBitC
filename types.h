#ifndef _EMBERBIT_TYPES_H_
#define _EMBERBIT_TYPES_H_

enum type_kind {
    TYPE_TRIVIAL,
    TYPE_ARRAY,
};
struct type {
    enum type_kind type;
    union {
        const char *trivial;
    } u;
};

#endif /* _EMBERBIT_TYPES_H_ */
