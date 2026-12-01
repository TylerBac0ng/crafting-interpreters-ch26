#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "compiler.h"
#include "memory.h"
#include "vm.h"

#define GC_HEAP_GROW_FACTOR 2

size_t allocationCount = 0;
size_t bytesAllocated = 0;
size_t gcCount = 0;

void* reallocate(void* pointer, size_t oldSize, size_t newSize) {
  bytesAllocated += newSize - oldSize;
  // Freeing a NULL array (like an empty chunk) isn't an allocation.
  if (pointer == NULL && newSize > 0) allocationCount++;

#ifndef COPYING_GC
  if (newSize > oldSize) {
#ifdef DEBUG_STRESS_GC
    collectGarbage();
#endif
    if (bytesAllocated > vm.nextGC) collectGarbage();
  }
#endif

  if (newSize == 0) {
    free(pointer);
    return NULL;
  }

  void* result = realloc(pointer, newSize);
  if (result == NULL) exit(1);
  return result;
}

// Frees the memory an object owns outside of itself.
static void releaseObject(Obj* object) {
  switch (objType(object)) {
    case OBJ_CLOSURE: {
      ObjClosure* closure = (ObjClosure*)object;
      FREE_ARRAY(ObjUpvalue*, closure->upvalues, closure->upvalueCount);
      break;
    }
    case OBJ_FUNCTION:
      freeChunk(&((ObjFunction*)object)->chunk);
      break;
    case OBJ_STRING:
      freeString((ObjString*)object);
      break;
    case OBJ_NATIVE:
    case OBJ_UPVALUE:
      break;
  }
}

void markValue(Value* value) {
  if (IS_OBJ(*value)) markObject(&value->as.obj);
}

void markArray(ValueArray* array) {
  for (int i = 0; i < array->count; i++) {
    markValue(&array->values[i]);
  }
}

// The references inside an object: the book's blackenObject().
static void traceReferences(Obj* object) {
  switch (objType(object)) {
    case OBJ_CLOSURE: {
      ObjClosure* closure = (ObjClosure*)object;
      MARK_OBJECT(closure->function);
      for (int i = 0; i < closure->upvalueCount; i++) {
        MARK_OBJECT(closure->upvalues[i]);
      }
      break;
    }
    case OBJ_FUNCTION: {
      ObjFunction* function = (ObjFunction*)object;
      MARK_OBJECT(function->name);
      markArray(&function->chunk.constants);
      break;
    }
    case OBJ_UPVALUE:
      markValue(&((ObjUpvalue*)object)->closed);
      break;
    case OBJ_NATIVE:
    case OBJ_STRING:
      break;
  }
}

#define MAX_ROOT_TABLES 16
static Table* rootTables[MAX_ROOT_TABLES];
static int rootTableCount = 0;

void addRootTable(Table* table) {
  if (rootTableCount == MAX_ROOT_TABLES) exit(1);
  rootTables[rootTableCount++] = table;
}

void removeRootTable(Table* table) {
  for (int i = 0; i < rootTableCount; i++) {
    if (rootTables[i] == table) {
      rootTables[i] = rootTables[--rootTableCount];
      return;
    }
  }
}

static void markRoots() {
  for (int i = 0; i < rootTableCount; i++) markTable(rootTables[i]);

  for (Value* slot = vm.stack; slot < vm.stackTop; slot++) {
    markValue(slot);
  }

  for (int i = 0; i < vm.frameCount; i++) {
    MARK_OBJECT(vm.frames[i].closure);
#ifndef ALWAYS_CLOSURE
    MARK_OBJECT(vm.frames[i].function);
#endif
  }

  // Each link is a root, so the copying collector updates the list as it
  // goes.
  for (ObjUpvalue** upvalue = &vm.openUpvalues; *upvalue != NULL;
       upvalue = &(*upvalue)->next) {
    MARK_OBJECT(*upvalue);
  }

  markTable(&vm.constGlobals);
#ifdef GLOBAL_TABLE
  markTable(&vm.globals);
#else
  markTable(&vm.globalNames);
  markArray(&vm.globalValues);
  markArray(&vm.globalIdentifiers);
#endif
  markCompilerRoots();
}

#ifndef COPYING_GC
// The book's mark-sweep collector, with a gray stack.

bool liveMark = true;

static Obj** grayStack = NULL;
static int grayCount = 0;
static int grayCapacity = 0;

static bool isMarked(Obj* object) {
  return objMarkBit(object) == liveMark;
}

void markObject(Obj** slot) {
  Obj* object = *slot;
  if (object == NULL || isMarked(object)) return;
  objSetMarkBit(object, liveMark);

  if (grayCapacity < grayCount + 1) {
    grayCapacity = GROW_CAPACITY(grayCapacity);
    // Not reallocate(), so it can't start another collection.
    grayStack = (Obj**)realloc(grayStack, sizeof(Obj*) * grayCapacity);
    if (grayStack == NULL) exit(1);
  }
  grayStack[grayCount++] = object;
}

bool survives(Obj** object) {
  return isMarked(*object);
}

static void freeObject(Obj* object) {
  ObjType type = objType(object);
  releaseObject(object);
  switch (type) {
    case OBJ_CLOSURE: FREE(ObjClosure, object); break;
    case OBJ_FUNCTION: FREE(ObjFunction, object); break;
    case OBJ_NATIVE: FREE(ObjNative, object); break;
    case OBJ_UPVALUE: FREE(ObjUpvalue, object); break;
    case OBJ_STRING: break; // freeString() freed it.
  }
}

static void sweep() {
  Obj* previous = NULL;
  Obj* object = vm.objects;
  while (object != NULL) {
    if (isMarked(object)) {
#ifdef CLEAR_MARKS
      objSetMarkBit(object, false);
#endif
      previous = object;
      object = objNext(object);
    } else {
      Obj* unreached = object;
      object = objNext(object);
      if (previous != NULL) {
        objSetNext(previous, object);
      } else {
        vm.objects = object;
      }
      freeObject(unreached);
    }
  }
#ifndef CLEAR_MARKS
  // 26.2: every live object's bit now equals liveMark. Flipping liveMark
  // makes them all unmarked for the next collection without touching them.
  liveMark = !liveMark;
#endif
}

void collectGarbage() {
#ifdef DEBUG_LOG_GC
  size_t before = bytesAllocated;
#endif
  gcCount++;

  markRoots();
  while (grayCount > 0) {
    traceReferences(grayStack[--grayCount]);
  }
  tableRemoveWhite(&vm.strings);
  sweep();

  vm.nextGC = bytesAllocated * GC_HEAP_GROW_FACTOR;
  if (vm.nextGC < 1024 * 1024) vm.nextGC = 1024 * 1024;
#ifdef DEBUG_LOG_GC
  printf("-- gc collected %zu bytes (from %zu to %zu) next at %zu\n",
         before - bytesAllocated, before, bytesAllocated, vm.nextGC);
#endif
}

void freeObjects() {
  Obj* object = vm.objects;
  while (object != NULL) {
    Obj* next = objNext(object);
    freeObject(object);
    object = next;
  }
  vm.objects = NULL;

  free(grayStack);
  grayStack = NULL;
  grayCount = 0;
  grayCapacity = 0;
}

#else
// 26.3: Cheney's copying collector. Objects live in one semispace, and
// allocating one just bumps a pointer. A collection copies everything the
// roots reach into a new semispace, then scans the copies from left to right
// and copies what they point at, so the unscanned part of the new space is
// the gray set. A copied object's header in the old space holds its new
// address. Everything else in the old space is garbage.
//
// Each collection mallocs a new space and frees the old one, so a pointer
// that wasn't updated points at freed memory, which AddressSanitizer
// catches. Some objects also own memory outside the heap (a function's
// chunk, a closure's upvalue array), so before the old space is freed it is
// walked once to release that memory for the objects that didn't survive.

#define ALIGN(size) (((size) + 7) & ~(size_t)7)

static char* heapStart = NULL;
static char* heapFree = NULL;
static char* heapEnd = NULL;
#ifndef DEBUG_STRESS_GC
static size_t heapCapacity = 1024 * 1024;
#endif

static size_t objectSize(Obj* object) {
  switch (objType(object)) {
    case OBJ_CLOSURE: return ALIGN(sizeof(ObjClosure));
    case OBJ_FUNCTION: return ALIGN(sizeof(ObjFunction));
    case OBJ_NATIVE: return ALIGN(sizeof(ObjNative));
    case OBJ_UPVALUE: return ALIGN(sizeof(ObjUpvalue));
    case OBJ_STRING:
#ifdef CONSTANT_STRINGS
      return ALIGN(sizeof(ObjString));
#else
      return ALIGN(sizeof(ObjString) + ((ObjString*)object)->length + 1);
#endif
  }
  return 0; // Unreachable.
}

// Copies an object into the new space the first time it is reached, and
// returns where it is now.
static Obj* forward(Obj* object) {
  // Already in the new space, if a reference is reached twice.
  if ((char*)object >= heapStart && (char*)object < heapFree) return object;
  if (objMarkBit(object)) return objNext(object);

  size_t size = objectSize(object);
  Obj* copy = (Obj*)heapFree;
  heapFree += size;
  memcpy(copy, object, size);

  // A closed upvalue points at its own closed field.
  if (objType(object) == OBJ_UPVALUE) {
    ObjUpvalue* upvalue = (ObjUpvalue*)object;
    if (upvalue->location == &upvalue->closed) {
      ((ObjUpvalue*)copy)->location = &((ObjUpvalue*)copy)->closed;
    }
  }

  objSetNext(object, copy);
  objSetMarkBit(object, true);
  return copy;
}

void markObject(Obj** slot) {
  if (*slot != NULL) *slot = forward(*slot);
}

bool survives(Obj** object) {
  if (!objMarkBit(*object)) return false;
  *object = objNext(*object);
  return true;
}

static void copyInto(size_t capacity) {
  char* fromStart = heapStart;
  char* fromEnd = heapFree;

  heapStart = malloc(capacity > 0 ? capacity : 1);
  if (heapStart == NULL) exit(1);
  heapFree = heapStart;
  heapEnd = heapStart + capacity;

  markRoots();
  for (char* scan = heapStart; scan < heapFree;) {
    Obj* object = (Obj*)scan;
    traceReferences(object);
    scan += objectSize(object);
  }
  tableRemoveWhite(&vm.strings);

  for (char* p = fromStart; p < fromEnd;) {
    Obj* object = (Obj*)p;
    p += objectSize(object);
    if (!objMarkBit(object)) releaseObject(object);
  }
  bytesAllocated -= (size_t)(fromEnd - fromStart) -
                    (size_t)(heapFree - heapStart);
  free(fromStart);
}

// Collects, and makes sure there is room for need more bytes.
static void collect(size_t need) {
  gcCount++;
#ifdef DEBUG_STRESS_GC
  // Exactly the room needed, so AddressSanitizer catches anything that
  // runs past the end too.
  copyInto((size_t)(heapFree - heapStart) + need);
#else
  // The new space only has to hold what survives, which is at most what is
  // in the old one.
  copyInto(heapCapacity);
  size_t live = (size_t)(heapFree - heapStart);
  if (live + need > heapCapacity / 2) {
    // More than half full after collecting: give the next cycle more room.
    while (live + need > heapCapacity / 2) {
      heapCapacity *= GC_HEAP_GROW_FACTOR;
    }
    copyInto(heapCapacity);
  }
  vm.nextGC = bytesAllocated * GC_HEAP_GROW_FACTOR;
  if (vm.nextGC < 1024 * 1024) vm.nextGC = 1024 * 1024;
#endif
}

void* heapAllocate(size_t size) {
  size = ALIGN(size);
#ifdef DEBUG_STRESS_GC
  collect(size);
#else
  // Also when the memory objects own outside the heap (like a function's
  // chunk) passes nextGC, since that alone never fills the semispace.
  if (heapFree == NULL || heapFree + size > heapEnd ||
      bytesAllocated > vm.nextGC) {
    collect(size);
  }
#endif

  void* result = heapFree;
  heapFree += size;
  bytesAllocated += size;
  allocationCount++;
  return result;
}

void collectGarbage() {
  collect(0);
}

void freeObjects() {
  for (char* p = heapStart; p < heapFree;) {
    Obj* object = (Obj*)p;
    p += objectSize(object);
    releaseObject(object);
  }
  bytesAllocated -= (size_t)(heapFree - heapStart);
  free(heapStart);
  heapStart = heapFree = heapEnd = NULL;
}
#endif
