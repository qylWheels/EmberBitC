#include "strpool.h"

#include <stdlib.h>

void strpool_init(struct strpool *pool) {
    pool->_strs = NULL;
    pool->_map = NULL;
}

void strpool_deinit(struct strpool *pool) {}

const char *strpool_get(struct strpool *pool, const char *begin,
                        const char *end) {}
