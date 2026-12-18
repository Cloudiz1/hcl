#include "../include/hcl_hashmap.h"
#include "__hash_cases.h"
#include "__internal_testing.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define PRIME32 2654435761U
#define PRIME64 11400714785074694797ULL

void xxhash3() {
    __hcl_print_test("xxhash3");
    size_t const buffer_size = 4160;

    u8 *const buffer = malloc(buffer_size);
    if (buffer == NULL) {
        fprintf(stderr, "could not allocate buffer.");
        exit(1);
    }

    u64 byte_gen = PRIME32;
    for (int i = 0; i < buffer_size; i++) {
        buffer[i] = (u8)(byte_gen >> 56);
        byte_gen *= PRIME64;
    }

    // recall the length is exactly i
    for (int i = 0; i < buffer_size; i++) {
        u64 expected = hash_cases[i];
        u64 hash = hcl_hash(buffer, i);
        if (hash != expected) {
            __hcl_fail();
            fprintf(stderr,
                    "    xxhash3 failed on case: %d.\n"
                    "    expected: %lX\n"
                    "    found:    %lX\n",
                    i, expected, hash);
            exit(1);
        }
    }

    __hcl_pass();
}

#include <stdbool.h>
hcl_define_map(int, int, int);
hcl_hash_eq(int);

void hcl_map() {
    __hcl_print_test("hcl map");

    hcl_arena *arena = hcl_arena_new(1024 * 1024);
    hcl_map_int *map = hcl_map_int_initc(arena, hcl_hash_int, hcl_eq_int, 16);

    // forces two reallocations
    for (int i = 0; i < 32; i++) {
        hcl_map_insert_int(map, i, i);
    }

    // __hcl_debug_int(map);
    for (int i = 0; i < 32; i++) {
        int v;

        if (!hcl_map_get_int(map, i, &v)) {
            __hcl_fail();
            fprintf(stderr, "    could not find value for key: %d.\n", i);
            exit(-1);
        }

        if (v != i) {
            __hcl_fail();
            fprintf(stderr, "    hcl map failed on case: %d.\n", i);
            exit(-1);
        }
    }

    __hcl_pass();
    hcl_arena_free(arena);
}

int main(void) {
    hcl_test("hash function");
    xxhash3();

    hcl_test("hashmap");
    hcl_map();
}
