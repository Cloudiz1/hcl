#include "hcl_map_wrapper.h"

#include <stdlib.h>

#include "hcl_hashmap.h"

hcl_define_map(int, int, int);
hcl_hash_eq(int);

struct hcl_bench_map {
    hcl_arena *arena;
    hcl_map_int *map;
};

hcl_bench_map *hcl_bench_map_create(size_t initial_cap, size_t arena_size) {
    // hcl_arena_new mmaps a fresh region each call; the map never frees old
    // tables, so give the arena plenty of room and measure used bytes via
    // the arena offset.
    hcl_bench_map *m = (hcl_bench_map *)malloc(sizeof(*m));
    if (!m)
        return NULL;

    m->arena = hcl_arena_new(arena_size);
    m->map = hcl_map_int_initc(m->arena, hcl_hash_int, hcl_eq_int, initial_cap);
    return m;
}

void hcl_bench_map_destroy(hcl_bench_map *m) {
    if (!m)
        return;
    hcl_arena_free(m->arena);
    free(m);
}

void hcl_bench_map_insert(hcl_bench_map *m, int key, int value) {
    hcl_map_int_insert(m->map, key, value);
}

bool hcl_bench_map_get(hcl_bench_map *m, int key, int *value) {
    return hcl_map_int_get(m->map, key, value);
}

size_t hcl_bench_map_len(hcl_bench_map *m) { return m->map->len; }
size_t hcl_bench_map_cap(hcl_bench_map *m) { return m->map->mask + 1; }

size_t hcl_bench_map_used_bytes(hcl_bench_map *m) {
    return sizeof(hcl_arena) + m->arena->offset;
}
