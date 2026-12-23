#ifndef HCL_BENCH_MAP_WRAPPER_H
#define HCL_BENCH_MAP_WRAPPER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hcl_bench_map hcl_bench_map;

hcl_bench_map *hcl_bench_map_create(size_t initial_cap, size_t arena_size);
void hcl_bench_map_destroy(hcl_bench_map *m);

void hcl_bench_map_insert(hcl_bench_map *m, int key, int value);
bool hcl_bench_map_get(hcl_bench_map *m, int key, int *value);

size_t hcl_bench_map_len(hcl_bench_map *m);
size_t hcl_bench_map_cap(hcl_bench_map *m);
/* Bytes consumed from the arena (includes old tables left behind by resizes). */
size_t hcl_bench_map_used_bytes(hcl_bench_map *m);

#ifdef __cplusplus
}
#endif

#endif
