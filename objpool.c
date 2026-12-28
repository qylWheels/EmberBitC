#include "objpool.h"
#include "utils.h"

#include "stb_ds.h"

void objpool_init(struct objpool *pool, size_t sz) {
    pool->_sz = sz;
    pool->_map = NULL;
    return;
}

void objpool_deinit(struct objpool *pool) {
    for (size_t i = 0; i < hmlenu(pool->_map); i++) {
        free(pool->_map[i].key);
    }
    hmfree(pool->_map);
    return;
}

void *objpool_get(struct objpool *pool) {
    void *obj = malloc(pool->_sz);
    if (obj == NULL) {
        panic("Failed to allocate memory for object");
    }
    hmput(pool->_map, obj, true);
    return obj;
}

void objpool_put(struct objpool *pool, void *obj) {
    ptrdiff_t i = hmgeti(pool->_map, obj);
    if (i == -1) {
        return;
    }
    hmdel(pool->_map, pool->_map[i].key);
    free(obj);
    return;
}

size_t objpool_count(const struct objpool *pool) { return hmlenu(pool->_map); }

void objpool_foreach(const struct objpool *pool,
                     void (*cb)(const void *obj, void *ctx), void *ctx) {
    for (size_t i = 0; i < hmlenu(pool->_map); i++) {
        cb(pool->_map[i].key, ctx);
    }
    return;
}
