// Chapter 26: times programs that make a lot of garbage, with and without a
// large set of live objects. bench/run.sh builds this with the default
// collector (8 byte header and flipped mark bits), with the book's header
// (BOOK_OBJ_HEADER, 26.1), with the book's clearing of mark bits
// (CLEAR_MARKS, 26.2), with both, and with the copying collector (26.3).
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "../src/memory.h"
#include "../src/vm.h"

#define RUNS 7

static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec / 1e9;
}

static int compareDoubles(const void* a, const void* b) {
  double x = *(const double*)a, y = *(const double*)b;
  return (x > y) - (x < y);
}

static void report(const char* label, const char* source) {
  double times[RUNS];
  size_t collections = gcCount;
  for (int i = 0; i < RUNS; i++) {
    double start = now();
    if (interpret(source) != INTERPRET_OK) exit(1);
    times[i] = now() - start;
  }
  qsort(times, RUNS, sizeof(double), compareDoubles);
  printf("  %-30s %7.1f ms %6zu collections\n", label, times[RUNS / 2] * 1000,
         (gcCount - collections) / RUNS);
}

int main(void) {
  initVM();
  printf("  sizeof(Obj) %zu, ObjString %zu, ObjUpvalue %zu, ObjClosure %zu\n",
         sizeof(Obj), sizeof(ObjString), sizeof(ObjUpvalue),
         sizeof(ObjClosure));

  report("2M garbage strings",
         "{ var s; for (var i = 0; i < 1000000; i = i + 1) s = \"a\" + str(i); }");
  report("300K garbage closures",
         "{ for (var i = 0; i < 300000; i = i + 1) {"
         "    fun f() { return i; } } }");

  // 200,000 closures stay alive (each with an upvalue), so every
  // collection has to mark and sweep them.
  interpret("fun node(next) { fun get() { return next; } return get; }"
            "var list = nil;"
            "for (var i = 0; i < 200000; i = i + 1) list = node(list);");
  report("2M garbage strings, 400K live",
         "{ var s; for (var i = 0; i < 1000000; i = i + 1) s = \"a\" + str(i); }");
  double times[RUNS];
  for (int i = 0; i < RUNS; i++) {
    double start = now();
    collectGarbage();
    times[i] = now() - start;
  }
  qsort(times, RUNS, sizeof(double), compareDoubles);
  printf("  %-30s %7.2f ms\n", "one full collection, 400K live",
         times[RUNS / 2] * 1000);

  freeVM();
  return 0;
}
