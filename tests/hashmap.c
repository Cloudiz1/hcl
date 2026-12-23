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

void hcl_map_simple() {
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

    // delete half the keys, then verify the rest survived
    for (int i = 0; i < 32; i += 2) {
        if (!hcl_map_delete_int(map, i)) {
            __hcl_fail();
            fprintf(stderr, "    could not delete key: %d.\n", i);
            exit(-1);
        }

        if (hcl_map_delete_int(map, i)) {
            __hcl_fail();
            fprintf(stderr, "    deleted key twice: %d.\n", i);
            exit(-1);
        }
    }

    if (hcl_map_delete_int(map, 999)) {
        __hcl_fail();
        fprintf(stderr, "    deleted missing key: 999.\n");
        exit(-1);
    }

    for (int i = 0; i < 32; i++) {
        int v;
        bool found = hcl_map_get_int(map, i, &v);

        if (i % 2 == 0) {
            if (found) {
                __hcl_fail();
                fprintf(stderr, "    found deleted key: %d.\n", i);
                exit(-1);
            }
        } else if (!found || v != i) {
            __hcl_fail();
            fprintf(stderr, "    lost remaining key: %d.\n", i);
            exit(-1);
        }
    }

    // reinsert deleted keys and update their values
    for (int i = 0; i < 32; i += 2) {
        hcl_map_insert_int(map, i, i * 10);
    }

    for (int i = 0; i < 32; i++) {
        int v;
        int expected = i % 2 == 0 ? i * 10 : i;

        if (!hcl_map_get_int(map, i, &v) || v != expected) {
            __hcl_fail();
            fprintf(stderr, "    bad value after reinsert for key: %d.\n", i);
            exit(-1);
        }
    }

    // clear and verify nothing remains
    hcl_map_clear_int(map);

    if (map->len != 0) {
        __hcl_fail();
        fprintf(stderr, "    clear left len = %zu.\n", map->len);
        exit(-1);
    }

    for (int i = 0; i < 32; i++) {
        int v;

        if (hcl_map_get_int(map, i, &v)) {
            __hcl_fail();
            fprintf(stderr, "    found key after clear: %d.\n", i);
            exit(-1);
        }
    }

    if (hcl_map_delete_int(map, 0)) {
        __hcl_fail();
        fprintf(stderr, "    deleted key from cleared map.\n");
        exit(-1);
    }

    // map is still usable after clear
    hcl_map_insert_int(map, 7, 70);
    int v;
    if (!hcl_map_get_int(map, 7, &v) || v != 70) {
        __hcl_fail();
        fprintf(stderr, "    could not insert after clear.\n");
        exit(-1);
    }

    __hcl_pass();
    hcl_arena_free(arena);
}

typedef struct {
    char *data;
    size_t len;
} String;

uint64_t hash_str(const String *s) {
    return hcl_hash(s->data, s->len);
}

bool eq_str(const String *a, const String *b) {
    if (a->len != b->len)
        return false;

    for (int i = 0; i < a->len; i++) {
        if (a->data[i] != b->data[i])
            return false;
    }

    return true;
}

hcl_define_map(String, int, foo);

String create_string(hcl_arena *a, const char *s, size_t len) {
    char *m = (char *)hcl_alloc(a, len);
    memcpy(m, s, len);
    return (String){.data = m, .len = len};
}

void hcl_map_struct() {
    __hcl_print_test("hcl map struct");

    hcl_arena *arena = hcl_arena_new(1024 * 1024);
    hcl_map_foo *map = hcl_map_foo_initc(arena, hash_str, eq_str, 16);
    String strings[16] = {
        create_string(arena, "ab", 2),
        create_string(arena, "bc", 2),
        create_string(arena, "cd", 2),
        create_string(arena, "de", 2),
        create_string(arena, "ef", 2),
        create_string(arena, "fg", 2),
        create_string(arena, "gh", 2),
        create_string(arena, "hi", 2), // omg hi!!
        create_string(arena, "ij", 2),
        create_string(arena, "jk", 2),
        create_string(arena, "kl", 2),
        create_string(arena, "lm", 2),
        create_string(arena, "mn", 2),
        create_string(arena, "no", 2),
        create_string(arena, "op", 2),
        create_string(arena, "pq", 2),
    };

    for (int i = 0; i < 16; i++) {
        hcl_map_insert_foo(map, strings[i], i * i);
    }

    for (int i = 0; i < 16; i++) {
        int v;
        hcl_map_get_foo(map, strings[i], &v);
        if (v != i * i) {
            __hcl_fail();
			exit(-1);
		}
    }

    // delete a couple of string keys and verify they are gone
    for (int i = 3; i <= 9; i += 6) {
        if (!hcl_map_delete_foo(map, strings[i])) {
            __hcl_fail();
            fprintf(stderr, "    could not delete string key: %d.\n", i);
            exit(-1);
        }

        if (hcl_map_delete_foo(map, strings[i])) {
            __hcl_fail();
            fprintf(stderr, "    deleted string key twice: %d.\n", i);
            exit(-1);
        }
    }

    for (int i = 0; i < 16; i++) {
        int v;
        bool found = hcl_map_get_foo(map, strings[i], &v);

        if (i == 3 || i == 9) {
            if (found) {
                __hcl_fail();
                fprintf(stderr, "    found deleted string key: %d.\n", i);
                exit(-1);
            }
        } else if (!found || v != i * i) {
            __hcl_fail();
            fprintf(stderr, "    lost remaining string key: %d.\n", i);
            exit(-1);
        }
    }

    // reinsert deleted string keys
    hcl_map_insert_foo(map, strings[3], 300);
    hcl_map_insert_foo(map, strings[9], 900);

    int v;
    if (!hcl_map_get_foo(map, strings[3], &v) || v != 300 ||
        !hcl_map_get_foo(map, strings[9], &v) || v != 900) {
        __hcl_fail();
        fprintf(stderr, "    bad value after string reinsert.\n");
        exit(-1);
    }

    // clear and verify nothing remains
    hcl_map_clear_foo(map);

    if (map->len != 0) {
        __hcl_fail();
        fprintf(stderr, "    clear left len = %zu.\n", map->len);
        exit(-1);
    }

    for (int i = 0; i < 16; i++) {
        if (hcl_map_get_foo(map, strings[i], &v)) {
            __hcl_fail();
            fprintf(stderr, "    found string key after clear: %d.\n", i);
            exit(-1);
        }
    }

    // map is still usable after clear
    hcl_map_insert_foo(map, strings[0], 42);
    if (!hcl_map_get_foo(map, strings[0], &v) || v != 42) {
        __hcl_fail();
        fprintf(stderr, "    could not insert string after clear.\n");
        exit(-1);
    }

	__hcl_pass();
    hcl_arena_free(arena);
}

int main(void) {
    hcl_test("hash function");
    xxhash3();

    hcl_test("hashmap");
    hcl_map_simple();
    hcl_map_struct();
}
