// 25.1: times programs with and without closures. bench/run.sh builds this
// two ways: the default, where only functions with upvalues are wrapped in
// closures, and with ALWAYS_CLOSURE, where every function is, as in the
// book. There is no garbage collector yet, so the programs that make
// functions in a loop only make 200,000 of them, to keep memory down.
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

// The median time to run source, in seconds.
static double timeProgram(const char* source) {
  double times[RUNS];
  for (int i = 0; i < RUNS; i++) {
    double start = now();
    if (interpret(source) != INTERPRET_OK) exit(1);
    times[i] = now() - start;
  }
  qsort(times, RUNS, sizeof(double), compareDoubles);
  return times[RUNS / 2];
}

static void report(const char* label, const char* source) {
  size_t before = allocationCount;
  double time = timeProgram(source);
  printf("  %-28s %7.1f ms %9zu allocations\n", label, time * 1000,
         (allocationCount - before) / RUNS);
}

int main(void) {
  initVM();

  printf(" Without closures:\n");
  report("fib(27)",
         "fun fib(n) { if (n < 2) return n; return fib(n - 2) + fib(n - 1); }"
         "fib(27);");
  report("5M calls, no upvalues",
         "fun nothing(x) {}"
         "{ for (var i = 0; i < 5000000; i = i + 1) nothing(i); }");
  report("200K declarations, no upval.",
         "{ for (var i = 0; i < 200000; i = i + 1) { fun f() {} } }");
  report("loop, no calls",
         "{ var sum = 0; var i = 0;"
         "  while (i < 10000000) { sum = sum + i * 2 - 1; i = i + 1; } }");

  printf(" With closures:\n");
  report("5M calls to a counter",
         "fun makeCounter() { var n = 0;"
         "  fun counter() { n = n + 1; return n; } return counter; }"
         "{ var counter = makeCounter();"
         "  for (var i = 0; i < 5000000; i = i + 1) counter(); }");
  report("200K closures made",
         "{ var x = 0;"
         "  for (var i = 0; i < 200000; i = i + 1) {"
         "    fun f() { return x; } } }");
  report("200K closures made + called",
         "{ var x = 0;"
         "  for (var i = 0; i < 200000; i = i + 1) {"
         "    fun f() { return x; } f(); } }");

  freeVM();
  return 0;
}
