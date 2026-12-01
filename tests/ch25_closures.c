// Chapter 25: closures and upvalues, only wrapping functions that have
// upvalues (25.1), a new loop variable for each iteration (25.2), and how
// closures work with my earlier changes: const (22.3), more than 256 locals
// and a stack that grows (22.4), and continue (23.2).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/memory.h"
#include "../src/vm.h"

// Runs a program, then prints how many values, frames and open upvalues it
// left behind. Every program should leave 0 of each, even after an error.
static void run(const char* source) {
  interpret(source);
  int open = 0;
  for (ObjUpvalue* upvalue = vm.openUpvalues; upvalue != NULL;
       upvalue = upvalue->next) {
    open++;
  }
  printf("stack: %d, frames: %d, open upvalues: %d\n",
         (int)(vm.stackTop - vm.stack), vm.frameCount, open);
}

// 25.1: how many blocks each iteration of a loop allocates. The program
// runs once with 1 iteration and once with 1001, so everything the compiler
// allocates cancels out.
static void allocationsPerIteration(const char* label, const char* body) {
  char source[512];
  size_t counts[2];
  int iterations[2] = {1, 1001};
  for (int i = 0; i < 2; i++) {
    snprintf(source, sizeof(source),
             "for (var i = 0; i < %d; i = i + 1) { %s }", iterations[i],
             body);
    size_t before = allocationCount;
    Entry* stringsEntries = vm.strings.entries;
    interpret(source);
    // Chapter 26: with a stress build, collected strings leave tombstones
    // in the VM's table of strings, so it can be rebuilt during either
    // run.
    counts[i] = allocationCount - before -
                (vm.strings.entries != stringsEntries);
  }
  printf("%s: %g\n", label, (double)(counts[1] - counts[0]) / 1000);
}

// A function with count locals and a closure that captures the ones named
// in captured, which is a format with one %d for each local's number.
static char* manyLocals(int count, const char* captured) {
  int size = count * 32 + 256;
  char* source = malloc(size);
  int length = snprintf(source, size, "fun outer() {");
  for (int i = 0; i < count; i++) {
    length += snprintf(source + length, size - length, " var v%d;", i);
  }
  length += snprintf(source + length, size - length, " fun inner() {");
  for (int i = 0; i < count; i++) {
    length += snprintf(source + length, size - length, captured, i);
  }
  snprintf(source + length, size - length, " } }");
  return source;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  setvbuf(stderr, NULL, _IONBF, 0);
  initVM();

  printf("-- the book's closures\n");
  run("fun outer() {"
      "  var x = \"outside\";"
      "  fun inner() { print x; }"
      "  inner();"
      "}"
      "outer();");
  // The variable outlives the function that declared it.
  run("fun makeClosure(value) {"
      "  fun closure() { print value; }"
      "  return closure;"
      "}"
      "var doughnut = makeClosure(\"doughnut\");"
      "var bagel = makeClosure(\"bagel\");"
      "doughnut(); bagel();");
  // Two closures share one variable, before and after it is closed.
  run("var globalSet; var globalGet;"
      "fun main() {"
      "  var a = \"initial\";"
      "  fun set(value) { a = value; }"
      "  fun get() { print a; }"
      "  globalSet = set; globalGet = get;"
      "  set(\"updated\"); get(); print a;"
      "}"
      "main(); globalGet(); globalSet(\"after return\"); globalGet();");
  // Three levels: the middle function gets an upvalue just to pass it on.
  run("fun outer() {"
      "  var x = \"value\";"
      "  fun middle() {"
      "    fun inner() { print x; }"
      "    print \"create inner closure\";"
      "    return inner;"
      "  }"
      "  print \"return from outer\";"
      "  return middle;"
      "}"
      "var mid = outer(); var in = mid(); in();");
  // Counters with their own state.
  run("fun makeCounter() {"
      "  var count = 0;"
      "  fun counter() { count = count + 1; return count; }"
      "  return counter;"
      "}"
      "var a = makeCounter(); var b = makeCounter();"
      "a(); a(); print a(); print b();");
  // A block's captured local is closed at the end of the block.
  run("var f;"
      "{ var a = \"block\"; fun g() { print a; } f = g; }"
      "{ var b = \"reuses the slot\"; f(); print b; }");
  // A local function can call itself, which captures its own variable.
  run("{ fun countdown(n) { if (n == 0) return \"done\";"
      "    return countdown(n - 1); }"
      "  print countdown(5); }");
  // Parameters can be captured too, and a closure's name is its function's.
  run("fun adder(n) { fun add(x) { return x + n; } return add; }"
      "var add5 = adder(5); print add5(10); print add5;"
      "print type(add5); print str(add5);");
  // A closure from one interpret() call, used by the next, as in the REPL.
  run("var saved; { var x = \"kept\"; fun f() { return x; } saved = f; }");
  run("print saved();");

  printf("-- errors in closures\n");
  run("fun outer() {\n"
      "  var x = nil;\n"
      "  fun inner() {\n"
      "    return x + 1;\n"
      "  }\n"
      "  return inner;\n"
      "}\n"
      "outer()();");
  // The error happens while an upvalue is still open.
  run("fun outer() {\n"
      "  var x = 1;\n"
      "  fun inner() { return x; }\n"
      "  inner + 1;\n"
      "}\n"
      "outer();");
  run("fun f() { var a = 1; fun g() { return a; } return g; } f()(1);");
  char* source = manyLocals(256, " v%d;");
  run(source);
  keepSource(source); // 19.2: strings can point into it.
  source = manyLocals(257, " v%d;");
  run(source);
  keepSource(source); // 19.2: strings can point into it.

  printf("-- 22.3 with closures: a captured const\n");
  run("fun f() { const c = 1; fun g() { c = 2; } }");
  run("fun f() { const c = 1;"
      "  fun g() { fun h() { c = 2; } } }");
  run("fun f() { const c = \"read only\"; fun g() { return c; } return g; }"
      "print f()();");

  printf("-- 22.4 with closures: slots past 255 and a growing stack\n");
  // The captured local is in slot 300, which needs the two byte index.
  source = manyLocals(300, "");
  strcpy(source + strlen(source) - 4,
         " v0 = \"first \"; v299 = \"last\"; return v0 + v299; }"
         " return inner; } print outer()();");
  run(source);
  keepSource(source); // 19.2: strings can point into it.
  // The stack grows while upvalues point into it, so they have to move.
  run("fun fill(n) {"
      "  var a0 = n; var a1 = n; var a2 = n; var a3 = n; var a4 = n;"
      "  var a5 = n; var a6 = n; var a7 = n; var a8 = n; var a9 = n;"
      "  var b0 = n; var b1 = n; var b2 = n; var b3 = n; var b4 = n;"
      "  var b5 = n; var b6 = n; var b7 = n; var b8 = n; var b9 = n;"
      "  if (n == 0) return 0;"
      "  return fill(n - 1);"
      "}"
      "fun outer() {"
      "  var x = \"before\";"
      "  fun get() { return x; }"
      "  fun set(value) { x = value; }"
      "  fill(40);"
      "  set(\"after\");"
      "  print get(); print x;"
      "  x = \"again\"; print get();"
      "}"
      "outer();");

  printf("-- 23.x with closures: continue and switch close upvalues\n");
  // Each iteration's x is a new variable, so continue has to close it.
  run("var a; var b; var i = 0;"
      "while (i < 2) {"
      "  var x = i;"
      "  fun f() { return x; }"
      "  if (i == 0) a = f; else b = f;"
      "  i = i + 1;"
      "  continue;"
      "}"
      "print a(); print b();");
  run("var a; var b; var i = 0;"
      "do { var x = \"do \" + str(i); fun f() { return x; }"
      "  if (i == 0) { a = f; i = i + 1; continue; } b = f; i = i + 1; }"
      "while (i < 2);"
      "print a(); print b();");
  run("var f; switch (1) { case 1: var y = \"case\"; fun g() { return y; }"
      "  f = g; } print f();");

  printf("-- 25.1: only functions with upvalues are closures\n");
  // Without upvalues, each iteration loads the same function, so they are
  // equal. With ALWAYS_CLOSURE each one is a new closure.
  run("var first; var second;"
      "for (var i = 0; i < 2; i = i + 1) {"
      "  fun f() { return 1; }"
      "  if (i == 0) first = f; else second = f;"
      "}"
      "print first == second;");
  allocationsPerIteration("no upvalues", "fun f() {}");
  allocationsPerIteration("no upvalues, called", "fun f() {} f();");
  allocationsPerIteration("one upvalue", "fun f() { return i; }");
  // A global function is never a closure without ALWAYS_CLOSURE.
  run("fun f() { return 1; } var g = f; print g == f;");

  printf("-- 25.2: a new loop variable for each iteration\n");
  // The book's design note: this printed 3 and 3.
  run("var globalOne; var globalTwo;"
      "fun main() {"
      "  for (var a = 1; a <= 2; a = a + 1) {"
      "    fun closure() { print a; }"
      "    if (globalOne == nil) globalOne = closure;"
      "    else globalTwo = closure;"
      "  }"
      "}"
      "main(); globalOne(); globalTwo();");
  // The same at the top level, with three closures.
  run("var f0; var f1; var f2;"
      "for (var i = 0; i < 3; i = i + 1) {"
      "  fun f() { return i; }"
      "  if (i == 0) f0 = f; if (i == 1) f1 = f; if (i == 2) f2 = f;"
      "}"
      "print str(f0()) + str(f1()) + str(f2());");
  // A change in the body carries on to the next iteration, and the closure
  // sees the value at the end of its iteration.
  run("var f0; var f1;"
      "for (var i = 0; i < 6; i = i + 1) {"
      "  fun f() { return i; }"
      "  if (f0 == nil) f0 = f; else if (f1 == nil) f1 = f;"
      "  i = i + 2;"
      "}"
      "print f0(); print f1();");
  // Each closure can change its own copy without touching the others.
  run("var inc0; var get0; var get1;"
      "for (var i = 0; i < 2; i = i + 1) {"
      "  fun inc() { i = i + 10; }"
      "  fun get() { return i; }"
      "  if (i == 0) { inc0 = inc; get0 = get; } else get1 = get;"
      "}"
      "inc0(); inc0(); print get0(); print get1();");
  // A continue before the closure that captures the variable.
  run("var f1; var f3;"
      "for (var i = 0; i < 4; i = i + 1) {"
      "  if (i == 0 or i == 2) continue;"
      "  fun f() { return i; }"
      "  if (i == 1) f1 = f; else f3 = f;"
      "}"
      "print f1(); print f3();");
  // No increment clause.
  run("var f0; var f1;"
      "for (var i = 0; i < 2;) {"
      "  fun f() { return i; }"
      "  if (i == 0) f0 = f; else f1 = f;"
      "  i = i + 1;"
      "}"
      "print f0(); print f1();");
  // Nested loops: each closure gets its own i and j.
  run("var first; var last;"
      "for (var i = 0; i < 2; i = i + 1) {"
      "  for (var j = 0; j < 2; j = j + 1) {"
      "    fun f() { return str(i) + str(j); }"
      "    if (first == nil) first = f; last = f;"
      "  }"
      "}"
      "print first(); print last();");
  // A loop that never captures its variable compiles the same as before.
  run("var sum = 0; for (var i = 0; i < 5; i = i + 1) sum = sum + i;"
      "print sum;");
  // A loop without var doesn't declare a variable, so there is only one.
  run("var i; var f0; var f1;"
      "fun outer() {"
      "  var k;"
      "  for (k = 0; k < 2; k = k + 1) {"
      "    fun f() { return k; }"
      "    if (k == 0) f0 = f; else f1 = f;"
      "  }"
      "}"
      "outer(); print f0(); print f1();");
  // Returning from inside the loop closes the variable too.
  run("fun find() {"
      "  for (var i = 0; i < 10; i = i + 1) {"
      "    fun f() { return i; }"
      "    if (i == 3) return f;"
      "  }"
      "}"
      "print find()();");

  freeVM();
  return 0;
}
