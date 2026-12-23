#ifndef HCL_HASHMAP
#define HCL_HASHMAP

#ifndef HCL_LOAD_FACTOR
#define HCL_LOAD_FACTOR 7 / 8
#endif

#define u8 uint8_t
#define u32 uint32_t
#define u64 uint64_t
#define u128 unsigned __int128
#define usize size_t

#include <assert.h>
#include <emmintrin.h>
#include <immintrin.h>
#include <mmintrin.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hcl_da.h"
#include "hcl_misc.h"

static const u32 PRIME32_1 = 0x9E3779B1U;           // 0b10011110001101110111100110110001
static const u32 PRIME32_2 = 0x85EBCA77U;           // 0b10000101111010111100101001110111
static const u32 PRIME32_3 = 0xC2B2AE3DU;           // 0b11000010101100101010111000111101
static const u64 PRIME64_1 = 0x9E3779B185EBCA87ULL; // 0b1001111000110111011110011011000110000101111010111100101010000111
static const u64 PRIME64_2 = 0xC2B2AE3D27D4EB4FULL; // 0b1100001010110010101011100011110100100111110101001110101101001111
static const u64 PRIME64_3 = 0x165667B19E3779F9ULL; // 0b0001011001010110011001111011000110011110001101110111100111111001
static const u64 PRIME64_4 = 0x85EBCA77C2B2AE63ULL; // 0b1000010111101011110010100111011111000010101100101010111001100011
static const u64 PRIME64_5 = 0x27D4EB2F165667C5ULL; // 0b0010011111010100111010110010111100010110010101100110011111000101
static const u64 PRIME_MX1 = 0x165667919E3779F9ULL; // 0b0001011001010110011001111001000110011110001101110111100111111001
static const u64 PRIME_MX2 = 0x9FB21C651E98DF25ULL; // 0b1001111110110010000111000110010100011110100110001101111100100101

// clang-format off
static const u8 __hcl_secret[192] = {
  0xb8, 0xfe, 0x6c, 0x39, 0x23, 0xa4, 0x4b, 0xbe, 0x7c, 0x01, 0x81, 0x2c, 0xf7, 0x21, 0xad, 0x1c,
  0xde, 0xd4, 0x6d, 0xe9, 0x83, 0x90, 0x97, 0xdb, 0x72, 0x40, 0xa4, 0xa4, 0xb7, 0xb3, 0x67, 0x1f,
  0xcb, 0x79, 0xe6, 0x4e, 0xcc, 0xc0, 0xe5, 0x78, 0x82, 0x5a, 0xd0, 0x7d, 0xcc, 0xff, 0x72, 0x21,
  0xb8, 0x08, 0x46, 0x74, 0xf7, 0x43, 0x24, 0x8e, 0xe0, 0x35, 0x90, 0xe6, 0x81, 0x3a, 0x26, 0x4c,
  0x3c, 0x28, 0x52, 0xbb, 0x91, 0xc3, 0x00, 0xcb, 0x88, 0xd0, 0x65, 0x8b, 0x1b, 0x53, 0x2e, 0xa3,
  0x71, 0x64, 0x48, 0x97, 0xa2, 0x0d, 0xf9, 0x4e, 0x38, 0x19, 0xef, 0x46, 0xa9, 0xde, 0xac, 0xd8,
  0xa8, 0xfa, 0x76, 0x3f, 0xe3, 0x9c, 0x34, 0x3f, 0xf9, 0xdc, 0xbb, 0xc7, 0xc7, 0x0b, 0x4f, 0x1d,
  0x8a, 0x51, 0xe0, 0x4b, 0xcd, 0xb4, 0x59, 0x31, 0xc8, 0x9f, 0x7e, 0xc9, 0xd9, 0x78, 0x73, 0x64,
  0xea, 0xc5, 0xac, 0x83, 0x34, 0xd3, 0xeb, 0xc3, 0xc5, 0x81, 0xa0, 0xff, 0xfa, 0x13, 0x63, 0xeb,
  0x17, 0x0d, 0xdd, 0x51, 0xb7, 0xf0, 0xda, 0x49, 0xd3, 0x16, 0x55, 0x26, 0x29, 0xd4, 0x68, 0x9e,
  0x2b, 0x16, 0xbe, 0x58, 0x7d, 0x47, 0xa1, 0xfc, 0x8f, 0xf8, 0xb8, 0xd1, 0x7a, 0xd0, 0x31, 0xce,
  0x45, 0xcb, 0x3a, 0x8f, 0x95, 0x16, 0x04, 0x28, 0xaf, 0xd7, 0xfb, 0xca, 0xbb, 0x4b, 0x40, 0x7e,
};
// clang-format on

static inline u32 __hcl_read4(const void *data, usize offset) {
    u32 d;
    memcpy(&d, (char *)data + offset, 4);
    return d;
}

static inline u64 __hcl_read8(const void *data, usize offset) {
    u64 d;
    memcpy(&d, (char *)data + offset, 8);
    return d;
}

static inline u64 __hcl_rs8(usize offset) {
    return __hcl_read8((void *)__hcl_secret, offset);
}

static inline u64 __hcl_avalanche(uint64_t x) {
    x ^= (x >> 37);
    x *= PRIME_MX1;
    x ^= (x >> 32);
    return x;
}

static inline u64 __hcl_avalanche64(uint64_t x) {
    x ^= (x >> 33);
    x *= PRIME64_2;
    x ^= (x >> 29);
    x *= PRIME64_3;
    x ^= (x >> 32);
    return x;
}

#define __hcl_rotl(x, r) ((x) << (r) | (x) >> (64 - (r)))

static inline u64 __hcl_hash_empty() {
    u64 s[2] = {__hcl_rs8(56), __hcl_rs8(64)};
    return __hcl_avalanche64(s[0] ^ s[1]);
}

static inline u64 __hcl_hash_1to3(const void *in, usize len) {
    const u8 *in_s = (u8 *)in;
    u32 combined = in_s[len - 1] | len << 8 | in_s[0] << 16 | in_s[len >> 1] << 24;
    u64 secret = __hcl_rs8(0);
    u32 high = secret >> 32;
    u32 low = secret;

    u64 val = high ^ low ^ combined;
    return __hcl_avalanche64(val);
}

static inline u64 __hcl_hash_4to8(const void *in, usize len) {
    u32 f = __hcl_read4(in, 0);
    u32 l = __hcl_read4(in, len - 4);
    u64 combined = l | (u64)f << 32;

    u64 secret[2] = {__hcl_rs8(8), __hcl_rs8(16)};
    u64 val = secret[0] ^ secret[1] ^ combined;

    val ^= __hcl_rotl(val, 49) ^ __hcl_rotl(val, 24);
    val *= PRIME_MX2;
    val ^= (val >> 35) + len;
    val *= PRIME_MX2;
    val ^= val >> 28;
    return val;
}

static inline u64 __hcl_hash_9to16(const void *in, usize len) {
    u64 f = __hcl_read8(in, 0);
    u64 l = __hcl_read8(in, len - 8);

    u64 s[2] = {
        __hcl_rs8(24) ^ __hcl_rs8(32),
        __hcl_rs8(40) ^ __hcl_rs8(48)};

    u64 low = s[0] ^ f;
    u64 high = s[1] ^ l;
    u128 mul_result = (u128)low * high;
    u64 hr = mul_result >> 64;
    u64 lr = mul_result;

    // TODO: __builtin_bswap64 is a gcc and clang instrinsic
    u64 val = len + __builtin_bswap64(low) + high + (lr ^ hr);
    return __hcl_avalanche(val);
}

static inline u64 __hcl_mix_step(u8 in[16], usize secret_offset) {
    u64 data[2] = {__hcl_read8(in, 0), __hcl_read8(in, 8)};
    u64 secret[2] = {__hcl_rs8(secret_offset), __hcl_rs8(secret_offset + 8)};
    u128 mul_res = (u128)(data[0] ^ secret[0]) * (data[1] ^ secret[1]);

    u64 higher = mul_res >> 64;
    u64 lower = mul_res;

    return lower ^ higher;
}

static inline u64 __hcl_hash_17to128(void *data, usize len) {
    u64 acc = len * PRIME64_1;
    u64 nrounds = ((len - 1) >> 5) + 1;

    u8 mix_step_in[16];
    for (int i = nrounds - 1; i >= 0; i--) {
        usize offset_s = i * 16;
        usize offset_e = len - i * 16 - 16;

        memcpy(mix_step_in, (char *)data + offset_s, 16);
        acc += __hcl_mix_step(mix_step_in, i * 32);

        memcpy(mix_step_in, (char *)data + offset_e, 16);
        acc += __hcl_mix_step(mix_step_in, i * 32 + 16);
    }

    return __hcl_avalanche(acc);
}

static inline u64 __hcl_hash_129to240(void *data, usize len) {
    u64 acc = len * PRIME64_1;

    for (int i = 0; i < 8; i++) {
        acc += __hcl_mix_step((u8 *)(char *)data + i * 16, i * 16);
    }

    acc = __hcl_avalanche(acc);

    u64 num_chunks = len >> 4;
    for (int i = 8; i < num_chunks; i++) {
        acc += __hcl_mix_step((u8 *)(char *)data + i * 16, (i - 8) * 16 + 3);
    }

    acc += __hcl_mix_step((u8 *)(char *)data + (len - 16), 119);
    return __hcl_avalanche(acc);
}

// all of these change with secret, but my secret is constant and default
#define HCL_SECRET_LEN 192
#define HCL_SPB 16 // stripesPerBlock
#define HCL_BLOCK_SIZE 1024

#define HCL_ADJACENT_SWAP _MM_SHUFFLE(1, 0, 3, 2)

static inline void __hcl_accumulate(u64 acc[8], const u64 stripe[8], usize secret_offset) {
#ifdef __AVX2__
    __m256i a1 = _mm256_load_si256((__m256i *)acc);
    __m256i a2 = _mm256_load_si256((__m256i *)(acc + 4));

    __m256i st1 = _mm256_loadu_si256((__m256i *)stripe);
    __m256i st2 = _mm256_loadu_si256((__m256i *)(stripe + 4));

    __m256i sw1 = _mm256_loadu_si256((const __m256i *)(__hcl_secret + secret_offset));
    __m256i sw2 = _mm256_loadu_si256((const __m256i *)(__hcl_secret + secret_offset + 32));

    // acc[i ^ 1] += stripe[i]
    a1 = _mm256_add_epi64(a1, _mm256_shuffle_epi32(st1, HCL_ADJACENT_SWAP));
    a2 = _mm256_add_epi64(a2, _mm256_shuffle_epi32(st2, HCL_ADJACENT_SWAP));

    // val = stripe[i] ^ secret_words[i]
    __m256i val_v1 = _mm256_xor_si256(st1, sw1);
    __m256i val_v2 = _mm256_xor_si256(st2, sw2);

    // equivalent to the higher = val >> 32; lower = val; trick
    __m256i val_v1_hi = _mm256_srli_epi64(val_v1, 32);
    __m256i val_v2_hi = _mm256_srli_epi64(val_v2, 32);

    // acc[i] += (u64) lower * higher
    // we can do this mul because epu32 takes 32 bits from each u64 and casts
    // into a u64
    a1 = _mm256_add_epi64(a1, _mm256_mul_epu32(val_v1, val_v1_hi));
    a2 = _mm256_add_epi64(a2, _mm256_mul_epu32(val_v2, val_v2_hi));

    _mm256_store_si256((__m256i *)acc, a1);
    _mm256_store_si256((__m256i *)(acc + 4), a2);
#else
    u64 secret_words[8];
    memcpy(secret_words, (char *)__hcl_secret + secret_offset, 64);

    for (int i = 0; i < 8; i++) {
        acc[i ^ 1] += stripe[i];

        u64 value = stripe[i] ^ secret_words[i];
        u32 higher = value >> 32;
        u32 lower = value;
        acc[i] += (u64)lower * higher;
    }
#endif
}

static inline void __hcl_round_accumulate(u64 acc[8], u8 block[HCL_BLOCK_SIZE]) {
    for (int n = 0; n < HCL_SPB; n++) {
        __hcl_accumulate(acc, (const u64 *)((const char *)block + n * 64), n * 8);
    }
}

static inline void __hcl_round_scramble(u64 acc[8]) {
#ifdef __AVX2__
    HCL_ASSUME_ALIGNED(acc, 32);
    __m256i v1 = _mm256_load_si256((__m256i *)acc);
    __m256i v2 = _mm256_load_si256((__m256i *)(acc + 4));

    __m128i shift_vector = _mm_cvtsi64_si128(47);

    // acc[i] ^= acc[i] >> 47
    v1 = _mm256_xor_si256(v1, _mm256_srl_epi64(v1, shift_vector));
    v2 = _mm256_xor_si256(v2, _mm256_srl_epi64(v2, shift_vector));

    // acc[i] ^= secret[HCL_SECRET_LEN:HCL_SECRET_LEN - 64 + i * 8]
    __m256i s1 = _mm256_loadu_si256((const __m256i *)(__hcl_secret + HCL_SECRET_LEN - 64));
    __m256i s2 = _mm256_loadu_si256((const __m256i *)(__hcl_secret + HCL_SECRET_LEN - 32));

    v1 = _mm256_xor_si256(v1, s1);
    v2 = _mm256_xor_si256(v2, s2);

    // acc[i] *= PRIME32_1
    __m256i prime_vector = _mm256_set1_epi64x(PRIME32_1);

    hcl_mm256_mul_epu64(v1, prime_vector);
    hcl_mm256_mul_epu64(v2, prime_vector);

    _mm256_store_si256((__m256i *)acc, v1);
    _mm256_store_si256((__m256i *)(acc + 4), v2);
#else
    for (int i = 0; i < 8; i++) {
        acc[i] ^= acc[i] >> 47;
        acc[i] ^= __hcl_rs8(HCL_SECRET_LEN - 64 + i * 8);
        acc[i] *= PRIME32_1;
    }
#endif
}

static inline void __hcl_round(u64 acc[8], u8 block[HCL_BLOCK_SIZE]) {
    __hcl_round_accumulate(acc, block);
    __hcl_round_scramble(acc);
}

static inline u64 __hcl_hash_large(void *data, usize len) {
    usize secret_offset = 11;

    u64 result = len * PRIME64_1;
    const u64 *last_stripe = (u64 *)((char *)data + len - 64);

    alignas(32) u64 acc[8] = {
        PRIME32_3, PRIME64_1, PRIME64_2, PRIME64_3,
        PRIME64_4, PRIME32_2, PRIME64_5, PRIME32_1};

    int i = 0;
    while (len > HCL_BLOCK_SIZE) {
        __hcl_round(acc, (u8 *)((char *)data + i * HCL_BLOCK_SIZE));
        len -= HCL_BLOCK_SIZE;
        i++;
    }

    usize n_full_stripes = (len - 1) / 64;
    for (int n = 0; n < n_full_stripes; n++) {
        u64 *stripe = (u64 *)((char *)data + i * HCL_BLOCK_SIZE + n * 64);
        __hcl_accumulate(acc, stripe, n * 8);
    }

    __hcl_accumulate(acc, last_stripe, HCL_SECRET_LEN - 71);

    u64 secret_words[8];
    memcpy(secret_words, (char *)__hcl_secret + secret_offset, 64);

    for (i = 0; i < 4; i++) {
        u128 mul_result = (u128)(acc[i * 2] ^ secret_words[i * 2]) *
                          (acc[i * 2 + 1] ^ secret_words[i * 2 + 1]);

        u64 higher = mul_result >> 64;
        u64 lower = mul_result;

        result += lower ^ higher;
    }

    return __hcl_avalanche(result);
}

static inline u64 hcl_hash(void *in, size_t len) {
    if (len == 0)
        return __hcl_hash_empty();
    else if (len <= 3)
        return __hcl_hash_1to3(in, len);
    else if (len <= 8)
        return __hcl_hash_4to8(in, len);
    else if (len <= 16)
        return __hcl_hash_9to16(in, len);
    else if (len <= 128)
        return __hcl_hash_17to128(in, len);
    else if (len <= 240)
        return __hcl_hash_129to240(in, len);
    else
        return __hcl_hash_large(in, len);
}

#define HCL_EMPTY 0b10000000
#define HCL_DELETED 0b11111110
#define HCL_GROUP_SIZE 16

// i am not making non simd implementations of these if your machine doesn't support SSE you just gotta die
static inline uint16_t __hcl_find_insertable(const uint8_t *control) {
    __m128i c = _mm_loadu_si128((__m128i *)control);
    return (uint16_t)_mm_movemask_epi8(c);
}

static inline uint16_t __hcl_find_eq(const uint8_t h2, const uint8_t *control) {
    __m128i l = _mm_set1_epi8(h2);
    __m128i c = _mm_loadu_si128((__m128i *)control);
    __m128i cmp = _mm_cmpeq_epi8(l, c);
    return (uint16_t)_mm_movemask_epi8(cmp);
}

// TODO: don't love the way im probing
static inline size_t __hcl_add_probe(size_t pos, size_t *probe, size_t mask) {
    *probe += HCL_GROUP_SIZE;
    return (pos + *probe) & mask;
}

#define HCL_GROUP_SIZE 16

static inline size_t __hcl_load_limit(size_t cap) {
    return (size_t)((float)HCL_LOAD_FACTOR * cap);
}

#define hcl_define_map(K, V, name)                                                                       \
    typedef struct {                                                                                     \
        K key;                                                                                           \
        V value;                                                                                         \
    } hcl_pair_##name;                                                                                   \
                                                                                                         \
    typedef struct {                                                                                     \
        hcl_arena *arena;                                                                                \
        size_t mask;        /* cap - 1, used more, saves ops */                                          \
        size_t len;         /* live slots */                                                             \
        size_t growth_left; /* remaining inserts before rehash; tombstones count against it */           \
        bool (*eq)(const K *, const K *);                                                                \
        uint64_t (*hash)(const K *);                                                                     \
        hcl_pair_##name *slots; /* backing array */                                                      \
        uint8_t *control;       /* control cap + 16, to avoid wrapping */                                \
    } hcl_map_##name;                                                                                    \
                                                                                                         \
    static inline hcl_map_##name *hcl_map_##name##_initc(                                                \
        hcl_arena *arena,                                                                                \
        uint64_t (*hash)(const K *),                                                                     \
        bool (*eq)(const K *, const K *),                                                                \
        size_t count) {                                                                                  \
                                                                                                         \
        assert(count >= HCL_GROUP_SIZE && HCL_IS_POWER2(count));                                         \
                                                                                                         \
        /* pick the larger alignment */                                                                  \
        size_t pa = alignof(hcl_pair_##name);                                                            \
        size_t ma = alignof(hcl_map_##name);                                                             \
        size_t alignment = pa > ma ? pa : ma;                                                            \
                                                                                                         \
        /* slots should be aligned too! */                                                               \
        size_t slots_off = (sizeof(hcl_map_##name) + pa - 1) & ~(pa - 1);                                \
        size_t slot_bytes = count * sizeof(hcl_pair_##name);                                             \
        size_t ctrl_off = slots_off + slot_bytes;                                                        \
        size_t ctrl_bytes = count + HCL_GROUP_SIZE;                                                      \
        size_t total_size = slots_off + slot_bytes + ctrl_bytes;                                         \
        void *mem = hcl_alloc_align(arena, total_size, alignment);                                       \
        hcl_map_##name *map = (hcl_map_##name *)mem;                                                     \
                                                                                                         \
        map->arena = arena;                                                                              \
        map->mask = count - 1;                                                                           \
        map->len = 0;                                                                                    \
        map->growth_left = __hcl_load_limit(map->mask + 1);                                              \
        map->hash = hash;                                                                                \
        map->eq = eq;                                                                                    \
                                                                                                         \
        map->slots = (hcl_pair_##name *)((char *)mem + slots_off);                                       \
        map->control = (uint8_t *)((char *)mem + ctrl_off);                                              \
                                                                                                         \
        memset(map->control, HCL_EMPTY, ctrl_bytes);                                                     \
        return map;                                                                                      \
    }                                                                                                    \
                                                                                                         \
    /* assumes no duplicate keys, and also doesnt resize or update header                                \
     * this should only be called while resizing or if the cap is guarenteed to be high enough*/         \
    static inline void __hcl_map_##name##_insert_fast(hcl_map_##name *map, const K key, const V value) { \
        uint64_t h = map->hash(&key);                                                                    \
        uint64_t h1 = h >> 7;                                                                            \
        uint8_t h2 = h & 0x7F;                                                                           \
                                                                                                         \
        size_t pos = h1 & map->mask;                                                                     \
        size_t probe = 0;                                                                                \
                                                                                                         \
        for (;;) {                                                                                       \
            uint16_t m = __hcl_find_insertable((uint8_t *)((char *)map->control + pos));                 \
            if (m) {                                                                                     \
                size_t i = (pos + __builtin_ctz(m)) & map->mask;                                         \
                map->slots[i] = (hcl_pair_##name){                                                       \
                    .key = key,                                                                          \
                    .value = value,                                                                      \
                };                                                                                       \
                                                                                                         \
                map->control[i] = h2;                                                                    \
                if (i < HCL_GROUP_SIZE)                                                                  \
                    map->control[map->mask + 1 + i] = h2;                                                \
                                                                                                         \
                return;                                                                                  \
            }                                                                                            \
                                                                                                         \
            pos = __hcl_add_probe(pos, &probe, map->mask);                                               \
        }                                                                                                \
    }                                                                                                    \
                                                                                                         \
    static inline void __hcl_map_##name##_rehash(hcl_map_##name *map, size_t ncap) {                     \
        size_t old_cap = map->mask + 1;                                                                  \
                                                                                                         \
        size_t control_bytes = ncap + HCL_GROUP_SIZE;                                                    \
        uint8_t *old_control = map->control;                                                             \
        uint8_t *new_control = (uint8_t *)hcl_alloc(map->arena, control_bytes);                          \
        memset(new_control, HCL_EMPTY, control_bytes);                                                   \
                                                                                                         \
        size_t slot_bytes = ncap * sizeof(hcl_pair_##name);                                              \
        hcl_pair_##name *old_slots = map->slots;                                                         \
        hcl_pair_##name *new_slots = (hcl_pair_##name *)hcl_alloc(map->arena, slot_bytes);               \
                                                                                                         \
        map->mask = ncap - 1;                                                                            \
        map->growth_left = __hcl_load_limit(ncap) - map->len;                                            \
        map->control = new_control;                                                                      \
        map->slots = new_slots;                                                                          \
                                                                                                         \
        for (size_t pos = 0; pos < old_cap; pos += HCL_GROUP_SIZE) {                                     \
            uint16_t m = ~__hcl_find_insertable((uint8_t *)((char *)old_control + pos));                 \
            while (m) {                                                                                  \
                /* omit mask, we know we have enough room */                                             \
                size_t i = pos + __builtin_ctz(m);                                                       \
                hcl_pair_##name pair = old_slots[i];                                                     \
                __hcl_map_##name##_insert_fast(map, pair.key, pair.value);                               \
                m &= m - 1;                                                                              \
            }                                                                                            \
        }                                                                                                \
    }                                                                                                    \
                                                                                                         \
    static inline void hcl_map_##name##_insert(hcl_map_##name *map, K key, V value) {                    \
        uint64_t h = map->hash(&key);                                                                    \
        uint64_t h1 = h >> 7;                                                                            \
        uint8_t h2 = h & 0x7F;                                                                           \
                                                                                                         \
        size_t pos = h1 & map->mask;                                                                     \
        size_t probe = 0;                                                                                \
        size_t target = SIZE_MAX;                                                                        \
                                                                                                         \
        for (;;) {                                                                                       \
            const uint8_t *ctrl = map->control + pos;                                                    \
            uint16_t m = __hcl_find_eq(h2, ctrl);                                                        \
                                                                                                         \
            /* two cases, we find that the key already exists, or we insert a new one */                 \
            while (m) { /* we found the same h2 hash */                                                  \
                size_t i = (pos + __builtin_ctz(m)) & map->mask;                                         \
                if (map->eq(&map->slots[i].key, &key)) {                                                 \
                    /* we found the same key! */                                                         \
                    map->slots[i].value = value;                                                         \
                    return;                                                                              \
                }                                                                                        \
                /* clears the bit we just checked */                                                     \
                m &= m - 1;                                                                              \
            }                                                                                            \
                                                                                                         \
            /* otherwise, we try to find an empty slot */                                                \
            if (target == SIZE_MAX) {                                                                    \
                uint16_t ins = __hcl_find_insertable(ctrl);                                              \
                                                                                                         \
                /* makes sure its not zero */                                                            \
                if (ins)                                                                                 \
                    target = (pos + __builtin_ctz(ins)) & map->mask;                                     \
            }                                                                                            \
                                                                                                         \
            /* if we find an empty block, we can be confident the key doesnt exist */                    \
            if (__hcl_find_eq(HCL_EMPTY, ctrl))                                                          \
                break;                                                                                   \
                                                                                                         \
            /* quadratic probing */                                                                      \
            pos = __hcl_add_probe(pos, &probe, map->mask);                                               \
        }                                                                                                \
                                                                                                         \
        /* key doesn't already exist */                                                                  \
        if (map->growth_left == 0) {                                                                     \
            /* rehash: same cap if live entries fit (purges tombstones), otherwise grow */               \
            size_t cap = map->mask + 1;                                                                  \
            size_t ncap = cap;                                                                           \
            if (map->len + 1 > __hcl_load_limit(cap))                                                    \
                ncap = cap * 2;                                                                          \
            __hcl_map_##name##_rehash(map, ncap);                                                        \
            __hcl_map_##name##_insert_fast(map, key, value);                                             \
            map->growth_left--;                                                                          \
            map->len++;                                                                                  \
            return;                                                                                      \
        }                                                                                                \
                                                                                                         \
        uint8_t old = map->control[target];                                                              \
        /* just insert */                                                                                \
        map->slots[target] = (hcl_pair_##name){                                                          \
            .key = key,                                                                                  \
            .value = value,                                                                              \
        };                                                                                               \
                                                                                                         \
        map->control[target] = h2;                                                                       \
        if (target < HCL_GROUP_SIZE)                                                                     \
            /* mirror lower bits */                                                                      \
            /* cap == mask + 1, so mirror starts at mask + 1 */                                          \
            map->control[map->mask + 1 + target] = h2;                                                   \
                                                                                                         \
        /* reuse deleted ones */                                                                         \
        if (old == HCL_EMPTY)                                                                            \
            map->growth_left--;                                                                          \
                                                                                                         \
        map->len++;                                                                                      \
    }                                                                                                    \
                                                                                                         \
    static inline size_t __hcl_map_##name##_find_slot(hcl_map_##name *map, const K *key) {               \
        uint64_t h = map->hash(key);                                                                     \
        uint64_t h1 = h >> 7;                                                                            \
        uint8_t h2 = h & 0x7F;                                                                           \
                                                                                                         \
        size_t pos = h1 & map->mask;                                                                     \
        size_t probe = 0;                                                                                \
                                                                                                         \
        for (;;) {                                                                                       \
            const uint8_t *ctrl = map->control + pos;                                                    \
            size_t m = __hcl_find_eq(h2, ctrl);                                                          \
                                                                                                         \
            /* resolve collisions */                                                                     \
            while (m) {                                                                                  \
                size_t i = (pos + __builtin_ctz(m)) & map->mask;                                         \
                if (map->eq(&map->slots[i].key, key))                                                    \
                    return i;                                                                            \
                m &= m - 1;                                                                              \
            }                                                                                            \
                                                                                                         \
            /* if we found an empty, the key is not in the map */                                        \
            if (__hcl_find_eq(HCL_EMPTY, ctrl))                                                          \
                break;                                                                                   \
                                                                                                         \
            /* otherwise, keep probing */                                                                \
            pos = __hcl_add_probe(pos, &probe, map->mask);                                               \
        }                                                                                                \
                                                                                                         \
        return SIZE_MAX;                                                                                 \
    }                                                                                                    \
                                                                                                         \
    static inline bool hcl_map_##name##_get(hcl_map_##name *map, K key, V *value) {                      \
        size_t i = __hcl_map_##name##_find_slot(map, &key);                                              \
        if (i == SIZE_MAX)                                                                               \
            return false;                                                                                \
        *value = map->slots[i].value;                                                                    \
        return true;                                                                                     \
    }                                                                                                    \
                                                                                                         \
    static inline bool hcl_map_##name##_delete(hcl_map_##name *map, K key) {                             \
        size_t i = __hcl_map_##name##_find_slot(map, &key);                                              \
        if (i == SIZE_MAX)                                                                               \
            return false;                                                                                \
                                                                                                         \
        map->control[i] = HCL_DELETED;                                                                   \
        if (i < HCL_GROUP_SIZE)                                                                          \
            map->control[map->mask + 1 + i] = HCL_DELETED;                                               \
                                                                                                         \
        map->len--;                                                                                      \
        return true;                                                                                     \
    }                                                                                                    \
                                                                                                         \
    static inline void hcl_map_##name##_clear(hcl_map_##name *map) {                                     \
        size_t cap = map->mask + 1;                                                                      \
        memset(map->control, HCL_EMPTY, cap + HCL_GROUP_SIZE);                                           \
        map->len = 0;                                                                                    \
        map->growth_left = __hcl_load_limit(cap);                                                        \
    }

#define __hcl_debug_int(map)                                                          \
    for (int i = 0; i < (map)->mask + 1; i += HCL_GROUP_SIZE) {                       \
        uint16_t m = ~__hcl_find_insertable((uint8_t *)((char *)(map)->control + i)); \
        printf("m: %016b\n", m);                                                      \
        while (m) {                                                                   \
            /* again, don't worry abt the mask since we're iterating */               \
            size_t pos = (i + __builtin_ctz(m));                                      \
            hcl_pair_int p = (map)->slots[pos];                                       \
            printf("%ld: (%d: %d)\n", pos, p.key, p.value);                           \
            m &= m - 1;                                                               \
        }                                                                             \
    }

#define hcl_hash_eq_alias(T, alias)               \
    uint64_t hcl_hash_##alias(const T *key) {     \
        return hcl_hash((void *)key, sizeof(T));  \
    }                                             \
                                                  \
    bool hcl_eq_##alias(const T *a, const T *b) { \
        return *a == *b;                          \
    }

#define hcl_hash_eq(T) hcl_hash_eq_alias(T, T)

/*
#ifdef HCL_INCLUDE_PRIMATIVES
#define HCL_MAP_PRIMATIVES(X) \
    X(short)                  \
    X(int)                    \
    X(long)                   \
    X(char)

#define X(T)                                  \
    uint64_t hcl_hash_##T(const T *key) {     \
        return hcl_hash(*key, sizeof(T));     \
    }                                         \
                                              \
    bool hcl_eq_##T(const T *a, const T *b) { \
        return *a == *b;                      \
    }

HCL_MAP_PRIMATIVES
#undef X

#endif // HCL_INCLUDE_PRIMATIVES
*/

// TODO: write a function that checks the control u64 for occupancy for insertion. simd first, iterative fallback.
// TODO: then write a function that checks for equality on the control. if only one match, return that. if two, compare both with eq
// it might be worth taking in some function as eq (its like impl hash imple eq!)

// NOTE TO SELF
// the deleted value in control is to signal whether or not the value inserted has overflowed
// 		as a hash stops when it finds an empty value
// HOWEVER, if there is already one empty element in the group, we can actually just immediately mark it as empty, as it would stop regardless!
//
// there is also a cool technique you can do called extendible hashing, which means we compose our swiss table out of one or more swiss tables
// some number of upper bits would be used to index into the array of tables, and then if one of the subtables grow too large, resizing that would be far less computationally expensive
// however, this may be overkill for HCL's needs

#endif
