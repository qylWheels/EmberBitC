#ifndef _EMBERBIT_STRPOOL_H_
#define _EMBERBIT_STRPOOL_H_

#include <stdbool.h>
struct strpool {
    struct {
        const char *key;
        bool value; /* Makes no sense, only for stb_map's happiness. */
    } *_map;
};

void strpool_init(struct strpool *pool);
void strpool_deinit(struct strpool *pool);
const char *strpool_get(struct strpool *pool, const char *begin,
                        const char *end);
const char *strpool_get2(struct strpool *pool, const char *s);

#endif /* _EMBERBIT_STRPOOL_H_ */
