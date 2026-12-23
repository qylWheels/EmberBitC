#include "strpool.h"

#include "stb_ds.h"

#include <stdlib.h>
#include <string.h>

void strpool_init(struct strpool *pool) {
    pool->_strs = NULL;
    pool->_map = NULL;
}

void strpool_deinit(struct strpool *pool) {
    /* Free strings. */
    for (int i = 0; i < arrlenu(pool->_strs); i++) {
        free((void *)pool->_strs[i]);
    }

    /* Free arr and map. */
    arrfree(pool->_strs);
    shfree(pool->_map);
}

static const char *strpool_clone_str(const char *begin, const char *end) {
    char *str = malloc(end - begin + 1); /* +1 for null terminator. */
    strncpy(str, begin, end - begin);
    str[end - begin] = '\0';
    return str;
}

const char *strpool_get(struct strpool *pool, const char *begin,
                        const char *end) {}
