#ifndef _EMBERBIT_UTILS_H_
#define _EMBERBIT_UTILS_H_

#include <stdio.h>
#include <stdlib.h>

/* Rust-like macros. */
#define todo(fmt, ...)                                                         \
    {                                                                          \
        fprintf(stderr, "todo (file: %s, line: %d): " fmt, __FILE__,           \
                __LINE__, ##__VA_ARGS__);                                      \
        abort();                                                               \
    }
#define unimplemented(fmt, ...)                                                \
    {                                                                          \
        fprintf(stderr, "unimplemented (file: %s, line: %d): " fmt, __FILE__,  \
                __LINE__, ##__VA_ARGS__);                                      \
        abort();                                                               \
    }
#define unreachable(fmt, ...)                                                  \
    {                                                                          \
        fprintf(stderr, "unreachable (file: %s, line: %d): " fmt, __FILE__,    \
                __LINE__, ##__VA_ARGS__);                                      \
        abort();                                                               \
    }
#define panic(fmt, ...)                                                        \
    {                                                                          \
        fprintf(stderr, "panic (file: %s, line: %d): " fmt, __FILE__,          \
                __LINE__, ##__VA_ARGS__);                                      \
        abort();                                                               \
    }

#endif /* _EMBERBIT_UTILS_H_ */
