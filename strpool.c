#include "strpool.h"

#include "stb_ds.h"

#include <stdlib.h>
#include <string.h>

void strpool_init(struct strpool *pool) { pool->_map = NULL; }

void strpool_deinit(struct strpool *pool) {
    /* Free strings. */
    for (size_t i = 0; i < shlenu(pool->_map); i++) {
        free((void *)pool->_map[i].key);
    }

    /* Free map. */
    shfree(pool->_map);
}

static const char *strpool_clone_str(const char *begin, const char *end) {
    char *str = malloc(end - begin + 1); /* +1 for null terminator. */
    strncpy(str, begin, end - begin);
    str[end - begin] = '\0';
    return str;
}

const char *strpool_get(struct strpool *pool, const char *begin,
                        const char *end) {
    const char *str = strpool_clone_str(begin, end);

    int i = shgeti(pool->_map, str);

    /* Found, return it. */
    if (i != -1) {
        return pool->_map[i].key;
    }

    /* Not found, add it. */
    shput(pool->_map, str, true);
    return str;
}

const char *strpool_get2(struct strpool *pool, const char *s) {
    return strpool_get(pool, s, s + strlen(s));
}
