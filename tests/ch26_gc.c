// Chapter 26: the garbage collector. Live objects survive any number of
// collections, garbage is freed, the table of strings is weak, and the
// object header is 8 bytes (26.1). Running this several times in a row also
// checks 26.2, since a mark bit that isn't flipped right would free live
// objects in the second collection. The copying build (26.3) runs it too.
#include <stdio.h>
#include <string.h>

#include "../src/memory.h"
#include "../src/vm.h"

static const char* yes(bool value) { return value ? "yes" : "no"; }

// The same hash as object.c, to look a string up without making it.
static uint32_t hash(const char* key) {
  uint32_t hash = 2166136261u;
  for (int i = 0; key[i] != '\0'; i++) {
    hash ^= (uint8_t)key[i];
    hash *= 16777619;
  }
  return hash;
}

static bool interned(const char* chars) {
  return tableFindString(&vm.strings, chars, (int)strlen(chars),
                         hash(chars)) != NULL;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  setvbuf(stderr, NULL, _IONBF, 0);
  initVM();

  printf("sizeof(Obj) = %zu\n", sizeof(Obj));

  // A closure, its closed upvalue and a string, kept only by globals.
  interpret("fun makeCounter() {"
            "  var n = 0;"
            "  fun counter() { n = n + 1; return n; }"
            "  return counter;"
            "}"
            "var counter = makeCounter();"
            "var name = \"gar\" + \"bage\";"
            "counter();");
  for (int i = 0; i < 5; i++) collectGarbage();
  interpret("print counter(); print name; print str(counter);");

  // Nothing new between two collections: nothing is freed or leaked.
  collectGarbage();
  size_t before = bytesAllocated;
  collectGarbage();
  printf("second collection frees nothing: %s\n",
         yes(bytesAllocated == before));

  // A string nothing refers to is freed, and the weak table forgets it.
  copyString("temporary", 9);
  printf("interned before: %s\n", yes(interned("temporary")));
  collectGarbage();
  printf("interned after: %s\n", yes(interned("temporary")));
  printf("back to the same bytes: %s\n", yes(bytesAllocated == before));

  // A string on the stack survives, with the same contents, even if the
  // copying collector moves it.
  push(OBJ_VAL(copyString("pinned", 6)));
  collectGarbage();
  collectGarbage();
  ObjString* pinned = AS_STRING(pop());
  printf("pinned: %.*s, still interned: %s\n", pinned->length, pinned->chars,
         yes(tableFindString(&vm.strings, "pinned", 6, hash("pinned")) ==
             pinned));

  // A program that makes about 2 MB of garbage strings, so the collector
  // runs on its own while closures and upvalues are open and closed.
  size_t collections = gcCount;
  interpret("var s = \"\";"
            "var last;"
            "for (var i = 0; i < 2000; i = i + 1) {"
            "  s = s + \"x\";"
            "  fun f() { return i; }"
            "  last = f;"
            "  counter();"
            "}"
            "print len(s); print counter(); print last();");
  printf("collected on its own: %s\n", yes(gcCount > collections));
  collectGarbage();
  printf("garbage freed (under 512 KB in use): %s\n",
         yes(bytesAllocated < 512 * 1024));

  printf("stack: %d, frames: %d\n", (int)(vm.stackTop - vm.stack),
         vm.frameCount);
  freeVM();
  printf("everything freed: %s\n", yes(bytesAllocated == 0));
  return 0;
}
