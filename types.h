#ifndef _EMBERBIT_TYPES_H_
#define _EMBERBIT_TYPES_H_

enum type_kind {
    TYPE_INT,
    TYPE_ARRAY,
    TYPE_FUNC,
};
struct type {
    enum type_kind type;
    union {
    } u;
};

#endif /* _EMBERBIT_TYPES_H_ */
