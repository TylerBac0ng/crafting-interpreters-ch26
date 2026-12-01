// flags: -DDEBUG_PRINT_CODE
// Chapter 25: the bytecode for closures. Only locals are used, so the
// global operands of the other builds don't change it.
#include <stdio.h>

#include "../src/vm.h"

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  setvbuf(stderr, NULL, _IONBF, 0);
  initVM();

  // 25.1: f captures x, so it is a closure. g captures nothing, so it is
  // loaded as a constant. x is closed at the end of the block.
  printf("-- a closure and a plain function\n");
  interpret("{ var x = 1; fun f() { return x; } fun g() {} }");

  // middle captures x only to pass it on to inner.
  printf("-- an upvalue of an upvalue\n");
  interpret("{ var x = 1; fun middle() { fun inner() { return x; } } }");

  // 25.2: OP_CLOSE_LOCAL at the end of each iteration, and continue jumps
  // forward to it.
  printf("-- a loop that captures its variable\n");
  interpret("{ for (var i = 0; i < 3; i = i + 1) {"
            "    if (i == 1) continue; fun f() { return i; } } }");

  // The same loop without the closure has no OP_CLOSE_LOCAL.
  printf("-- a loop that doesn't\n");
  interpret("{ for (var i = 0; i < 3; i = i + 1) {"
            "    if (i == 1) continue; print i; } }");

  freeVM();
  return 0;
}
