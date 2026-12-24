#ifndef _EMBERBIT_UTILS_H_
#define _EMBERBIT_UTILS_H_

#include <stdio.h>
#include <stdlib.h>

/* Rust-like macros. */
#define todo(fmt, ...)                                                         \
    {                                                                          \
        fprintf(stderr, "todo: " fmt, ##__VA_ARGS__);                          \
        abort();                                                               \
    }
#define unimplemented(fmt, ...)                                                \
    {                                                                          \
        fprintf(stderr, "unimplemented: " fmt, ##__VA_ARGS__);                 \
        abort();                                                               \
    }
#define unreachable(fmt, ...)                                                  \
    {                                                                          \
        fprintf(stderr, "unreachable: " fmt, ##__VA_ARGS__);                   \
        abort();                                                               \
    }
#define panic(fmt, ...)                                                        \
    {                                                                          \
        fprintf(stderr, "panic: " fmt, ##__VA_ARGS__);                         \
        abort();                                                               \
    }

#endif /* _EMBERBIT_UTILS_H_ */
