#include "hcl_hashmap.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <new>
#include <random>
#include <unordered_map>
#include <vector>

#ifdef __linux__
#include <sched.h>
#endif

hcl_define_map(int, int, int);
hcl_hash_eq(int);

using Clock = std::chrono::steady_clock;

static constexpr size_t N = 1'000'000;
static constexpr int WARMUPS = 2;
static constexpr int TRIALS = 9;

enum Workload {
    W_INSERT_GROW,
    W_INSERT_PRESIZE,
    W_UPDATE,
    W_LOOKUP_HIT,
    W_LOOKUP_MISS,
    W_DELETE,
    W_COUNT
};

static const char *const WORKLOAD_NAMES[W_COUNT] = {
    "insert_grow", "insert_presize", "update", "lookup_hit", "lookup_miss", "delete",
};

struct Sample {
    double ns[W_COUNT] = {};
    double grow_bpe = 0;
    double presize_bpe = 0;
};

struct Stat {
    double median;
    double mad;
};

static Stat summarize(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    double med = v[v.size() / 2];
    for (double &x : v)
        x = std::fabs(x - med);
    std::sort(v.begin(), v.end());
    return Stat{med, v[v.size() / 2]};
}

static double ns_between(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::nano>(b - a).count();
}

template <class T> static inline void do_not_optimize(T &value) {
    asm volatile("" : "+r"(value) : : "memory");
}

static int pin_to_cpu() {
#ifdef __linux__
    cpu_set_t allowed;
    CPU_ZERO(&allowed);
    if (sched_getaffinity(0, sizeof(allowed), &allowed) != 0)
        return -1;

    for (int cpu = 0; cpu < CPU_SETSIZE; cpu++) {
        if (!CPU_ISSET(cpu, &allowed))
            continue;
        cpu_set_t one;
        CPU_ZERO(&one);
        CPU_SET(cpu, &one);
        if (sched_setaffinity(0, sizeof(one), &one) != 0)
            return -1;
        return cpu;
    }
#endif
    return -1;
}

struct AllocState {
    size_t current = 0;
    size_t peak = 0;
};

template <class T> struct CountingAlloc {
    using value_type = T;
    AllocState *state;

    CountingAlloc(AllocState *s) : state(s) {}
    template <class U> CountingAlloc(const CountingAlloc<U> &o) : state(o.state) {}
    CountingAlloc() = delete;

    T *allocate(size_t n) {
        size_t bytes = n * sizeof(T);
        state->current += bytes;
        if (state->current > state->peak)
            state->peak = state->current;
        return static_cast<T *>(::operator new(bytes));
    }

    void deallocate(T *p, size_t n) {
        state->current -= n * sizeof(T);
        ::operator delete(p);
    }

    template <class U> bool operator==(const CountingAlloc<U> &o) const { return state == o.state; }
    template <class U> bool operator!=(const CountingAlloc<U> &o) const { return state != o.state; }
};

using StdMapBase =
    std::unordered_map<int, int, std::hash<int>, std::equal_to<int>,
                       CountingAlloc<std::pair<const int, int>>>;

struct StdMap {
    AllocState state;
    StdMapBase map{CountingAlloc<std::pair<const int, int>>(&state)};

    explicit StdMap(size_t n, bool presized) {
        if (presized)
            map.reserve(n);
    }

    void insert(int k, int v) { map[k] = v; }
    bool get(int k, int *out) {
        auto it = map.find(k);
        if (it == map.end())
            return false;
        *out = it->second;
        return true;
    }
    bool erase(int k) { return map.erase(k) != 0; }
    size_t size() const { return map.size(); }
    double bytes_per_entry(size_t n) const { return static_cast<double>(state.peak) / n; }
};

// Choose power-of-two capacity whose growth_left (floor(0.875 * cap)) >= n.
static size_t hcl_presize_cap(size_t n) {
    size_t cap = 16;
    while (static_cast<size_t>(0.875f * static_cast<float>(cap)) < n)
        cap <<= 1;
    return cap;
}

static size_t arena_size_for(size_t n) {
    size_t want = n * 128;
    size_t min = 64ULL << 20;
    return want > min ? want : min;
}

struct HclMap {
    hcl_arena *arena = nullptr;
    hcl_map_int *map = nullptr;

    explicit HclMap(size_t n, bool presized) {
        arena = hcl_arena_new(arena_size_for(n));
        map = hcl_map_int_initc(arena, hcl_hash_int, hcl_eq_int,
                                presized ? hcl_presize_cap(n) : 16);
    }
    ~HclMap() { hcl_arena_free(arena); }
    HclMap(const HclMap &) = delete;
    HclMap &operator=(const HclMap &) = delete;

    void insert(int k, int v) { hcl_map_int_insert(map, k, v); }
    bool get(int k, int *out) { return hcl_map_int_get(map, k, out); }
    bool erase(int k) { return hcl_map_int_delete(map, k); }
    size_t size() const { return map->len; }
    double bytes_per_entry(size_t n) const {
        return static_cast<double>(sizeof(hcl_arena) + arena->offset) / n;
    }
};

struct Inputs {
    size_t n;
    std::vector<int> keys;
    std::vector<int> op_keys;
    std::vector<int> miss_keys;
};

static std::vector<int> shuffled_keys(size_t n, uint32_t seed) {
    std::vector<int> keys(n);
    for (size_t i = 0; i < n; i++)
        keys[i] = static_cast<int>(i);
    std::shuffle(keys.begin(), keys.end(), std::mt19937(seed));
    return keys;
}

static Inputs make_inputs(size_t n) {
    Inputs in;
    in.n = n;
    in.keys = shuffled_keys(n, 0xC0FFEE);
    in.op_keys = shuffled_keys(n, 0x1234567);
    in.miss_keys = shuffled_keys(n, 0xBEEF);
    for (int &k : in.miss_keys)
        k += static_cast<int>(n);
    return in;
}

template <class Map> static Sample measure_round(const Inputs &in) {
    Sample s;
    const double dn = static_cast<double>(in.n);

    {
        Map m(in.n, false);
        auto t0 = Clock::now();
        for (int k : in.keys)
            m.insert(k, k ^ 0x5a5a);
        auto t1 = Clock::now();
        s.ns[W_INSERT_GROW] = ns_between(t0, t1) / dn;
        s.grow_bpe = m.bytes_per_entry(in.n);
        size_t sz = m.size();
        do_not_optimize(sz);
    }

    {
        Map m(in.n, true);
        auto t0 = Clock::now();
        for (int k : in.keys)
            m.insert(k, k ^ 0x5a5a);
        auto t1 = Clock::now();
        s.ns[W_INSERT_PRESIZE] = ns_between(t0, t1) / dn;
        s.presize_bpe = m.bytes_per_entry(in.n);
        size_t sz = m.size();
        do_not_optimize(sz);
    }

    {
        Map m(in.n, true);
        for (int k : in.keys)
            m.insert(k, k * 2);

        auto t0 = Clock::now();
        for (int k : in.op_keys)
            m.insert(k, k * 3 + 1);
        auto t1 = Clock::now();
        s.ns[W_UPDATE] = ns_between(t0, t1) / dn;
        size_t sz = m.size();
        do_not_optimize(sz);

        long long sum = 0;
        t0 = Clock::now();
        for (int k : in.op_keys) {
            int v;
            if (m.get(k, &v))
                sum += v;
        }
        t1 = Clock::now();
        do_not_optimize(sum);
        s.ns[W_LOOKUP_HIT] = ns_between(t0, t1) / dn;

        sum = 0;
        t0 = Clock::now();
        for (int k : in.miss_keys) {
            int v;
            if (m.get(k, &v))
                sum += v;
        }
        t1 = Clock::now();
        do_not_optimize(sum);
        s.ns[W_LOOKUP_MISS] = ns_between(t0, t1) / dn;

        long long removed = 0;
        t0 = Clock::now();
        for (int k : in.op_keys)
            removed += m.erase(k);
        t1 = Clock::now();
        do_not_optimize(removed);
        s.ns[W_DELETE] = ns_between(t0, t1) / dn;

        size_t left = m.size();
        do_not_optimize(left);
    }

    return s;
}

int main() {
    int cpu = pin_to_cpu();
    Inputs in = make_inputs(N);

    std::vector<double> hcl_ns[W_COUNT], std_ns[W_COUNT];
    double hcl_grow_bpe = 0, hcl_presize_bpe = 0;
    double std_grow_bpe = 0, std_presize_bpe = 0;

    for (int round = 0; round < WARMUPS + TRIALS; round++) {
        Sample hcl, std;
        if ((round & 1) == 0) {
            hcl = measure_round<HclMap>(in);
            std = measure_round<StdMap>(in);
        } else {
            std = measure_round<StdMap>(in);
            hcl = measure_round<HclMap>(in);
        }

        if (round < WARMUPS)
            continue;

        for (int i = 0; i < W_COUNT; i++) {
            hcl_ns[i].push_back(hcl.ns[i]);
            std_ns[i].push_back(std.ns[i]);
        }
        hcl_grow_bpe = hcl.grow_bpe;
        hcl_presize_bpe = hcl.presize_bpe;
        std_grow_bpe = std.grow_bpe;
        std_presize_bpe = std.presize_bpe;
    }

    char cpu_buf[32];
    if (cpu >= 0)
        snprintf(cpu_buf, sizeof(cpu_buf), "%d", cpu);
    else
        snprintf(cpu_buf, sizeof(cpu_buf), "unpinned");

    printf("N=%zu  trials=%d  warmups=%d  cpu=%s\n\n", N, TRIALS, WARMUPS, cpu_buf);
    printf("%-15s %19s %19s %9s\n", "workload", "hcl ns/op", "std ns/op", "speedup");
    for (int i = 0; i < W_COUNT; i++) {
        Stat h = summarize(hcl_ns[i]);
        Stat s = summarize(std_ns[i]);
        printf("%-15s %7.2f +/- %6.2f %7.2f +/- %6.2f %8.2fx\n", WORKLOAD_NAMES[i], h.median,
               h.mad, s.median, s.mad, s.median / h.median);
    }

    printf("\nmemory (bytes/entry):\n");
    printf("%-15s %12s %15s\n", "", "insert_grow", "insert_presize");
    printf("%-15s %12.1f %15.1f\n", "hcl_swiss", hcl_grow_bpe, hcl_presize_bpe);
    printf("%-15s %12.1f %15.1f\n", "std_unordered", std_grow_bpe, std_presize_bpe);

    return 0;
}
