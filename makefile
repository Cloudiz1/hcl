.PHONY: run clean bench
all: simd

simd:
	clear
	echo "TESTS"
	@mkdir -p build
	@for f in $$(find $(dir) -name "*.c"); do \
		out=build/$$(basename $$f .c); \
		gcc $$f -g -fsanitize=address -fno-omit-frame-pointer -march=native -I include/ -Wall -Werror -o $$out || exit 1; \
		ASAN_OPTIONS=detect_leaks=0 ./$$out || exit 1; \
	done

full:
	clear
	@mkdir -p build
	@for f in $$(find $(dir) -name "*.c"); do \
		out=build/$$(basename $$f .c); \
		gcc $$f -g -I include/ -Wall -Werror -o $$out || exit 1; \
		./$$out || exit 1; \
	done

CXX ?= g++
BENCH_CFLAGS ?= -O3 -march=native -DNDEBUG -Wall -Wextra -Wno-sign-compare
BENCH_CXXFLAGS ?= -O3 -march=native -DNDEBUG -Wall -Wextra -Wno-sign-compare

bench:
	@mkdir -p build
	gcc -c bench/hcl_map_wrapper.c $(BENCH_CFLAGS) -I include/ -I bench -o build/hcl_map_wrapper.o
	$(CXX) bench/hashmap_bench.cpp build/hcl_map_wrapper.o $(BENCH_CXXFLAGS) -I include/ -I bench -o build/hashmap_bench
	./build/hashmap_bench

dir = tests
run:
	gcc $(dir)/$(f).c -I include/ -Wall -Werror -Wpedantic -o build/$(f)
	./build/$(f)

expand:
	gcc $(dir)/$(f).c -I include/ -E -P -o build/$(f)_expanded.c

expandh:
	gcc include/$(f).h -E -P -o build/$(f)_expanded.h

clean:
	rm -r build/*
