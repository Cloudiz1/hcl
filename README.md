# HCL

A collection of header-only libraries: bump allocator, generic dynamic arrays, and a SIMD Swiss-table hash map with xxhash3.

## Contents

| Header | Description |
|---|---|
| `include/hcl_arena.h` | Bump allocator |
| `include/hcl_da.h` | Dynamic arrays |
| `include/hcl_da_generic.h` | `_Generic` dispatch helpers on DAs |
| `include/hcl_hashmap.h` | Swiss-table hash maps; xxhash3 hash function |
| `include/hcl_misc.h` | internal helpers |

## Requirements

- C11 compiler for lib and tests
	- Requires GCC/Clang
	- POSIX `mmap`
- C++17 compiler for the benchmark only
- Hash map requires x86-64 with SSE2; AVX2 is optional

## Benchmark 

Compares HCL's implementation of an `int->int` map against C++'s `std::unordered_map<int, int>`. Benched with 1 million entries, 2 warmup rounds, and 9 measured rounds. Picked median ± MAD (median absolute deviation) over p10-p90 so a single outlier doesn't skew the results. Below are benchmarks I measured on an i7-10610U (pinned to one CPU core; flags: `-O3 -march=native -DNDEBUG`).

| workload | hcl ns/op | std ns/op | speedup |
| --- | ---: | ---: | ---: |
| insert_grow | 53.18 ± 0.88 | 178.98 ± 5.17 | 3.37× |
| insert_presize | 19.23 ± 0.03 | 68.31 ± 6.88 | 3.55× |
| update | 33.89 ± 0.73 | 194.29 ± 7.04 | 5.73× |
| lookup_hit | 33.32 ± 0.87 | 76.48 ± 3.56 | 2.29× |
| lookup_miss | 13.89 ± 0.37 | 112.05 ± 5.14 | 8.07× |
| delete | 34.06 ± 0.80 | 329.08 ± 4.62 | 9.66× |

### Workloads:
- `insert_grow`: measures the typical case, inserting from a minimally sized map (including resizing).
- `insert_presize`: inserting given a preallocated map.
- `update`: overwrites existing key-value pairs.
- `lookup_hit`: looks up all existing keys (that is, each key we look up exists).
- `lookup_miss`: the opposite of `lookup_hit`, every key we look up does not exist.
- `delete`: deletes all existing keys.

The most useful of these benchmarks are `insert_grow` and `lookup_hit`. The other benchmarks are helpful, but those two measure the most common ways to use a hash map.

### Memory (bytes / entry):

|  | insert_grow | insert_presize |
| --- | ---: | ---: |
| hcl_swiss | 37.7 | 18.9 |
| std_unordered | 28.7 | 24.5 |

The `hcl_arena` (which `hcl_map` wraps) doesn't free old data. The arena was designed to group multiple objects into the same lifetime. This is why `insert_grow` takes more memory, as resizing doesn't free the old backing array.

## Example Hash Map Code
```C
#include "hcl_hashmap.h"
hcl_define_map(int, int, int); // takes Key, Value, Alias
hcl_hash_eq(int);              // expands to a hash and eq function

int main(void) {
	hcl_arena *arena = hcl_arena_new(1 << 20);
	// hcl_hash_int and hcl_eq_int were expanded from hcl_hash_eq(int)
	hcl_map_int *map = hcl_map_int_initc(arena, hcl_hash_int, hcl_eq_int, 16);
	hcl_map_int_insert(map, 42, 7);
	int v;
	bool ok = hcl_map_int_get(map, 42, &v);
}
```

## Quick Start
Run `make` to run the included tests (requires SSE). Run `make bench` to run the benchmarks (requires C++17 + SSE).
