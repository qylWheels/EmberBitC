#include "strpool.h"

#include "stb_ds.h"

#include <stdlib.h>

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

const char *strpool_get(struct strpool *pool, const char *begin,
                        const char *end) {}
