#ifndef _EMBERBIT_OBJPOOL_H_
#define _EMBERBIT_OBJPOOL_H_

#include <stdbool.h>
#include <stddef.h>

/* Fixed-size object pool. */
struct objpool {
    size_t _sz;
    struct {
        void *key;
        bool value; /* Makes no sense, only for stb_map's happiness. */
    } *_map;
};

void objpool_init(struct objpool *pool, size_t sz);
void objpool_deinit(struct objpool *pool);
void *objpool_get(struct objpool *pool);
void objpool_put(struct objpool *pool, void *obj);
size_t objpool_count(const struct objpool *pool);
void objpool_foreach(const struct objpool *pool,
                     void (*cb)(const void *obj, void *ctx), void *ctx);

#endif /* _EMBERBIT_OBJPOOL_H_ */
