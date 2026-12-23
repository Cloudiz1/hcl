#include "hcl_map_wrapper.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static volatile long long g_sink = 0;

struct CountingAllocState {
    size_t current = 0;
    size_t peak = 0;
};

template <class T> struct CountingAlloc {
    using value_type = T;
    CountingAllocState *state;

    CountingAlloc(CountingAllocState *s) : state(s) {}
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
    std::unordered_map<int, int, std::hash<int>, std::equal_to<int>, CountingAlloc<std::pair<const int, int>>>;

struct StdMap {
    CountingAllocState alloc_state;
    StdMapBase map{CountingAlloc<std::pair<const int, int>>(&alloc_state)};

    void reserve(size_t n) { map.reserve(n); }
    void insert(int k, int v) { map[k] = v; }
    bool get(int k, int *out) {
        auto it = map.find(k);
        if (it == map.end())
            return false;
        *out = it->second;
        return true;
    }
    size_t bytes_current() const { return alloc_state.current; }
    size_t bytes_peak() const { return alloc_state.peak; }
    size_t size() const { return map.size(); }
};

struct HclMap {
    hcl_bench_map *map = nullptr;

    HclMap(size_t initial_cap, size_t arena_size) {
        map = hcl_bench_map_create(initial_cap, arena_size);
        if (!map) {
            fprintf(stderr, "failed to create hcl map\n");
            exit(1);
        }
    }
    ~HclMap() { hcl_bench_map_destroy(map); }
    HclMap(const HclMap &) = delete;
    HclMap &operator=(const HclMap &) = delete;

    void insert(int k, int v) { hcl_bench_map_insert(map, k, v); }
    bool get(int k, int *out) { return hcl_bench_map_get(map, k, out); }
    size_t bytes_current() const { return hcl_bench_map_used_bytes(map); }
    size_t bytes_peak() const { return hcl_bench_map_used_bytes(map); }
    size_t size() const { return hcl_bench_map_len(map); }
    size_t cap() const { return hcl_bench_map_cap(map); }
};

// HCL allocates up front; choose a power-of-two capacity whose growth_left
// (floor(0.875 * cap)) is at least n so insert never resizes.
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

static double ns_between(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::nano>(b - a).count();
}

struct Stats {
    double median_ns_per_op;
    double best_ns_per_op;
};

template <class F> static Stats run_trials(size_t ops, int warmups, int trials, F &&trial) {
    for (int i = 0; i < warmups; i++)
        trial();
    std::vector<double> times;
    times.reserve(trials);
    for (int i = 0; i < trials; i++) {
        double total_ns = trial();
        times.push_back(total_ns / static_cast<double>(ops));
    }
    std::sort(times.begin(), times.end());
    return Stats{times[times.size() / 2], times.front()};
}

static std::vector<int> make_keys(size_t n, uint32_t seed) {
    std::vector<int> keys(n);
    for (size_t i = 0; i < n; i++)
        keys[i] = static_cast<int>(i);
    std::mt19937 rng(seed);
    std::shuffle(keys.begin(), keys.end(), rng);
    return keys;
}

// ---------------------------------------------------------------------------
// Correctness cross-check against std::unordered_map
// ---------------------------------------------------------------------------

static bool g_validation_ok = true;

static void check(bool cond, const char *msg) {
    if (!cond) {
        fprintf(stderr, "  VALIDATION FAILED: %s\n", msg);
        g_validation_ok = false;
    }
}

static void validate_container(size_t n, bool use_presize) {
    auto keys = make_keys(n, 12345);
    size_t arena_size = arena_size_for(n);

    bool presize = use_presize;
    std::unique_ptr<HclMap> hcl;
    if (presize)
        hcl = std::make_unique<HclMap>(hcl_presize_cap(n), arena_size);
    else
        hcl = std::make_unique<HclMap>(16, arena_size);

    auto reference = std::make_unique<StdMap>();
    if (presize)
        reference->reserve(n);

    size_t initial_cap = hcl->cap();
    for (size_t i = 0; i < n; i++) {
        int k = keys[i];
        int v = static_cast<int>(i * 3 + 1);
        hcl->insert(k, v);
        reference->insert(k, v);
    }

    check(hcl->size() == n, "hcl size after insert");
    check(reference->size() == n, "std size after insert");
    if (presize)
        check(hcl->cap() == initial_cap, "hcl presized map did not resize");

    for (size_t i = 0; i < n; i++) {
        int k = keys[i];
        int a = 0, b = 0;
        bool ha = hcl->get(k, &a);
        bool hb = reference->get(k, &b);
        check(ha && hb, "lookup hit returns true");
        check(a == b, "lookup hit value matches reference");
    }
    for (size_t i = 0; i < n; i++) {
        int k = static_cast<int>(n + i);
        int a = 0, b = 0;
        bool ha = hcl->get(k, &a);
        bool hb = reference->get(k, &b);
        check(!ha && !hb, "lookup miss returns false");
    }

    // Update existing keys.
    for (size_t i = 0; i < n; i++) {
        int k = keys[i];
        int v = static_cast<int>(i * 7 + 3);
        hcl->insert(k, v);
        reference->insert(k, v);
    }
    check(hcl->size() == n, "hcl size unchanged after update");
    for (size_t i = 0; i < n; i++) {
        int k = keys[i];
        int a = 0, b = 0;
        bool ha = hcl->get(k, &a);
        bool hb = reference->get(k, &b);
        check(ha && hb, "post-update lookup hit");
        check(a == b, "post-update value matches reference");
    }

    if (presize)
        check(hcl->cap() == initial_cap, "hcl presized map did not resize after update");
}

// ---------------------------------------------------------------------------
// Workloads
// ---------------------------------------------------------------------------

struct Results {
    Stats insert_grow, insert_presize, update, lookup_hit, lookup_miss;
    size_t grow_bytes = 0, presize_bytes = 0;
};

static Results bench_std(size_t n, const std::vector<int> &keys,
                         const std::vector<int> &op_keys,
                         const std::vector<int> &miss_keys) {
    Results r;
    const int warmups = 2;
    const int trials = 5;

    // Fresh insert, growing from an empty map.
    r.insert_grow = run_trials(n, warmups, trials, [&]() {
        StdMap m;
        auto t0 = Clock::now();
        for (int k : keys)
            m.insert(k, k ^ 0x5a5a);
        auto t1 = Clock::now();
        g_sink += m.size();
        return ns_between(t0, t1);
    });

    // Fresh insert into a reserved map.
    r.insert_presize = run_trials(n, warmups, trials, [&]() {
        StdMap m;
        m.reserve(n);
        auto t0 = Clock::now();
        for (int k : keys)
            m.insert(k, k ^ 0x5a5a);
        auto t1 = Clock::now();
        g_sink += m.size();
        return ns_between(t0, t1);
    });

    // Footprint after growing / presized insert.
    {
        StdMap m;
        for (int k : keys)
            m.insert(k, k);
        r.grow_bytes = m.bytes_peak();
    }
    {
        StdMap m;
        m.reserve(n);
        for (int k : keys)
            m.insert(k, k);
        r.presize_bytes = m.bytes_peak();
    }

    // Build map once for update and lookup workloads.
    StdMap lookups;
    lookups.reserve(n);
    for (int k : keys)
        lookups.insert(k, k * 2);

    const size_t reps = n < 100000 ? 100000 / n : 1;

    r.update = run_trials(n * reps, warmups, trials, [&]() {
        auto t0 = Clock::now();
        for (size_t rep = 0; rep < reps; rep++)
            for (int k : op_keys)
                lookups.insert(k, k * 3 + 1);
        auto t1 = Clock::now();
        g_sink += lookups.size();
        return ns_between(t0, t1);
    });

    r.lookup_hit = run_trials(n * reps, warmups, trials, [&]() {
        long long sum = 0;
        size_t found = 0;
        auto t0 = Clock::now();
        for (size_t rep = 0; rep < reps; rep++)
            for (int k : op_keys) {
                int v;
                if (lookups.get(k, &v)) {
                    sum += v;
                    found++;
                }
            }
        auto t1 = Clock::now();
        g_sink += sum + static_cast<long long>(found);
        if (found != n * reps) {
            fprintf(stderr, "lookup_hit found %zu/%zu\n", found, n * reps);
            exit(1);
        }
        return ns_between(t0, t1);
    });

    r.lookup_miss = run_trials(n * reps, warmups, trials, [&]() {
        long long sum = 0;
        size_t hits = 0;
        auto t0 = Clock::now();
        for (size_t rep = 0; rep < reps; rep++)
            for (int k : miss_keys) {
                int v;
                if (lookups.get(k, &v)) {
                    sum += v;
                    hits++;
                }
            }
        auto t1 = Clock::now();
        g_sink += sum + static_cast<long long>(hits);
        if (hits != 0) {
            fprintf(stderr, "lookup_miss got %zu unexpected hits\n", hits);
            exit(1);
        }
        return ns_between(t0, t1);
    });

    return r;
}

static Results bench_hcl(size_t n, const std::vector<int> &keys,
                         const std::vector<int> &op_keys,
                         const std::vector<int> &miss_keys) {
    Results r;
    const int warmups = 2;
    const int trials = 5;
    const size_t arena_size = arena_size_for(n);
    const size_t presize_cap = hcl_presize_cap(n);

    r.insert_grow = run_trials(n, warmups, trials, [&]() {
        HclMap m(16, arena_size);
        auto t0 = Clock::now();
        for (int k : keys)
            m.insert(k, k ^ 0x5a5a);
        auto t1 = Clock::now();
        g_sink += static_cast<long long>(m.size());
        return ns_between(t0, t1);
    });

    r.insert_presize = run_trials(n, warmups, trials, [&]() {
        HclMap m(presize_cap, arena_size);
        auto t0 = Clock::now();
        for (int k : keys)
            m.insert(k, k ^ 0x5a5a);
        auto t1 = Clock::now();
        g_sink += static_cast<long long>(m.size());
        return ns_between(t0, t1);
    });

    {
        HclMap m(16, arena_size);
        for (int k : keys)
            m.insert(k, k);
        r.grow_bytes = m.bytes_peak();
    }
    {
        HclMap m(presize_cap, arena_size);
        for (int k : keys)
            m.insert(k, k);
        r.presize_bytes = m.bytes_peak();
    }

    HclMap lookups(presize_cap, arena_size);
    for (int k : keys)
        lookups.insert(k, k * 2);

    const size_t reps = n < 100000 ? 100000 / n : 1;

    r.update = run_trials(n * reps, warmups, trials, [&]() {
        auto t0 = Clock::now();
        for (size_t rep = 0; rep < reps; rep++)
            for (int k : op_keys)
                lookups.insert(k, k * 3 + 1);
        auto t1 = Clock::now();
        g_sink += static_cast<long long>(lookups.size());
        return ns_between(t0, t1);
    });

    r.lookup_hit = run_trials(n * reps, warmups, trials, [&]() {
        long long sum = 0;
        size_t found = 0;
        auto t0 = Clock::now();
        for (size_t rep = 0; rep < reps; rep++)
            for (int k : op_keys) {
                int v;
                if (lookups.get(k, &v)) {
                    sum += v;
                    found++;
                }
            }
        auto t1 = Clock::now();
        g_sink += sum + static_cast<long long>(found);
        if (found != n * reps) {
            fprintf(stderr, "hcl lookup_hit found %zu/%zu\n", found, n * reps);
            exit(1);
        }
        return ns_between(t0, t1);
    });

    r.lookup_miss = run_trials(n * reps, warmups, trials, [&]() {
        long long sum = 0;
        size_t hits = 0;
        auto t0 = Clock::now();
        for (size_t rep = 0; rep < reps; rep++)
            for (int k : miss_keys) {
                int v;
                if (lookups.get(k, &v)) {
                    sum += v;
                    hits++;
                }
            }
        auto t1 = Clock::now();
        g_sink += sum + static_cast<long long>(hits);
        if (hits != 0) {
            fprintf(stderr, "hcl lookup_miss got %zu unexpected hits\n", hits);
            exit(1);
        }
        return ns_between(t0, t1);
    });

    return r;
}

static void row(const char *container, const char *workload, size_t n, const Stats &s,
                size_t bytes_per_entry) {
    double mops = 1000.0 / s.median_ns_per_op;
    if (bytes_per_entry)
        printf("%-18s %-14s %9zu %10.2f %10.2f %10.2f %10.2f\n", container, workload, n,
               s.median_ns_per_op, s.best_ns_per_op, mops,
               static_cast<double>(bytes_per_entry));
    else
        printf("%-18s %-14s %9zu %10.2f %10.2f %10.2f %10s\n", container, workload, n,
               s.median_ns_per_op, s.best_ns_per_op, mops, "-");
}

int main() {
    printf("=== correctness validation ===\n");
    for (bool presize : {false, true}) {
        for (size_t n : {size_t(1000), size_t(20000)}) {
            validate_container(n, presize);
            printf("  %s n=%zu: %s\n", presize ? "presized" : "growing", n,
                   g_validation_ok ? "ok" : "FAILED");
        }
    }
    if (!g_validation_ok) {
        fprintf(stderr, "validation failed; aborting benchmark\n");
        return 1;
    }

    printf("\n=== benchmark (median ns/op, best ns/op, Mops/s, bytes/entry) ===\n");
    printf("%-18s %-14s %9s %10s %10s %10s %10s\n", "container", "workload", "N", "median_ns",
           "best_ns", "Mops/s", "bytes/entry");

    for (size_t n : {size_t(1000000)}) {
        auto keys = make_keys(n, 0xC0FFEE);
        // Independent order for update/lookup so node-based maps don't get a
        // sequential walk matching their allocation order.
        auto op_keys = make_keys(n, 0x1234567);
        auto miss_keys = make_keys(n, 0xBEEF);
        for (int &k : miss_keys)
            k = static_cast<int>(k + n);

        auto hcl = bench_hcl(n, keys, op_keys, miss_keys);
        auto std_default = bench_std(n, keys, op_keys, miss_keys);

        row("hcl_swiss", "insert_grow", n, hcl.insert_grow, hcl.grow_bytes / n);
        row("hcl_swiss", "insert_presize", n, hcl.insert_presize, hcl.presize_bytes / n);
        row("hcl_swiss", "update", n, hcl.update, 0);
        row("hcl_swiss", "lookup_hit", n, hcl.lookup_hit, 0);
        row("hcl_swiss", "lookup_miss", n, hcl.lookup_miss, 0);

        row("std_unordered", "insert_grow", n, std_default.insert_grow,
            std_default.grow_bytes / n);
        row("std_unordered", "insert_presize", n, std_default.insert_presize,
            std_default.presize_bytes / n);
        row("std_unordered", "update", n, std_default.update, 0);
        row("std_unordered", "lookup_hit", n, std_default.lookup_hit, 0);
        row("std_unordered", "lookup_miss", n, std_default.lookup_miss, 0);
        printf("\n");
        fflush(stdout);
    }

    printf("sink=%lld\n", g_sink);
    return 0;
}
