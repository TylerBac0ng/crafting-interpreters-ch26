#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "memory.h"
#include "object.h"
#include "table.h"
#include "value.h"
#include "vm.h"

#define ALLOCATE_OBJ(type, objectType) \
    (type*)allocateObject(sizeof(type), objectType)

// Memory for an object, with its header set. It isn't on vm.objects yet.
static Obj* newObjectMemory(size_t size, ObjType type) {
#ifdef COPYING_GC
  Obj* object = (Obj*)heapAllocate(size);
  initObjHeader(object, type, NULL, false);
#else
  Obj* object = (Obj*)reallocate(NULL, 0, size);
  // 26.2: a new object starts unmarked, whichever value that is right now.
  initObjHeader(object, type, NULL, !liveMark);
#endif
#ifndef BOOK_OBJ_HEADER
  // 26.1: the compact header only has room for a 48 bit pointer.
  if (((uintptr_t)object >> 48) != 0) {
    fprintf(stderr, "Object address doesn't fit in 48 bits.\n");
    exit(1);
  }
#endif
  return object;
}

// Puts an object on the list the sweep walks.
static void trackObject(Obj* object) {
#ifndef COPYING_GC
  objSetMarkBit(object, !liveMark);
  objSetNext(object, vm.objects);
  vm.objects = object;
#endif
}

static Obj* allocateObject(size_t size, ObjType type) {
  Obj* object = newObjectMemory(size, type);
  trackObject(object);
  return object;
}

ObjClosure* newClosure(ObjFunction* function) {
  ObjUpvalue** upvalues = ALLOCATE(ObjUpvalue*, function->upvalueCount);
  for (int i = 0; i < function->upvalueCount; i++) {
    upvalues[i] = NULL;
  }

  // The collector can run while the closure is allocated, and with
  // COPYING_GC that moves the function.
  push(OBJ_VAL(function));
  ObjClosure* closure = ALLOCATE_OBJ(ObjClosure, OBJ_CLOSURE);
  function = AS_FUNCTION(pop());
  closure->function = function;
  closure->upvalues = upvalues;
  closure->upvalueCount = function->upvalueCount;
  return closure;
}

ObjFunction* newFunction() {
  ObjFunction* function = ALLOCATE_OBJ(ObjFunction, OBJ_FUNCTION);
  function->arity = 0;
  function->upvalueCount = 0;
  function->name = NULL;
  initChunk(&function->chunk);
  return function;
}

ObjNative* newNative(NativeFn function, int arity, const char* name) {
  ObjNative* native = ALLOCATE_OBJ(ObjNative, OBJ_NATIVE);
  native->function = function;
  native->arity = arity;
  native->name = name;
  return native;
}

ObjUpvalue* newUpvalue(Value* slot) {
  ObjUpvalue* upvalue = ALLOCATE_OBJ(ObjUpvalue, OBJ_UPVALUE);
  upvalue->closed = NIL_VAL;
  upvalue->location = slot;
  upvalue->next = NULL;
  return upvalue;
}

static uint32_t hashString(const char* key, int length) {
  uint32_t hash = 2166136261u;
  for (int i = 0; i < length; i++) {
    hash ^= (uint8_t)key[i];
    hash *= 16777619;
  }
  return hash;
}

// A string only goes on the object list once it is known to be unique, so
// finishString() can throw away a duplicate without unlinking it.
static ObjString* addString(ObjString* string, uint32_t hash) {
  string->hash = hash;
  trackObject((Obj*)string);
  // Growing the table can start a collection.
  push(OBJ_VAL(string));
  tableSet(&vm.strings, OBJ_VAL(string), NIL_VAL);
  pop();
  return string;
}

ObjString* makeString(int length) {
#ifdef CONSTANT_STRINGS
  char* chars = ALLOCATE(char, length + 1);
  ObjString* string = (ObjString*)newObjectMemory(sizeof(ObjString),
                                                  OBJ_STRING);
  string->ownsChars = true;
  string->chars = chars;
#else
  ObjString* string = (ObjString*)newObjectMemory(
      sizeof(ObjString) + length + 1, OBJ_STRING);
#endif
  string->length = length;
  return string;
}

char* stringBuffer(ObjString* string) {
  return (char*)string->chars;
}

ObjString* finishString(ObjString* string) {
  char* chars = stringBuffer(string);
  chars[string->length] = '\0';

  uint32_t hash = hashString(chars, string->length);
  ObjString* interned = tableFindString(&vm.strings, chars, string->length,
                                        hash);
  if (interned != NULL) {
    freeString(string);
    return interned;
  }

  return addString(string, hash);
}

ObjString* copyString(const char* chars, int length) {
  uint32_t hash = hashString(chars, length);
  ObjString* interned = tableFindString(&vm.strings, chars, length, hash);
  if (interned != NULL) return interned;

  ObjString* string = makeString(length);
  memcpy(stringBuffer(string), chars, length);
  stringBuffer(string)[length] = '\0';
  return addString(string, hash);
}

ObjString* literalString(const char* chars, int length) {
#ifdef CONSTANT_STRINGS
  uint32_t hash = hashString(chars, length);
  ObjString* interned = tableFindString(&vm.strings, chars, length, hash);
  if (interned != NULL) return interned;

  ObjString* string = (ObjString*)newObjectMemory(sizeof(ObjString),
                                                  OBJ_STRING);
  string->ownsChars = false;
  string->length = length;
  string->chars = chars;
  return addString(string, hash);
#else
  return copyString(chars, length);
#endif
}

// With COPYING_GC the string itself is left in the heap as garbage, and only
// what it owns outside the heap is freed.
void freeString(ObjString* string) {
#ifdef CONSTANT_STRINGS
  if (string->ownsChars) {
    FREE_ARRAY(char, (char*)string->chars, string->length + 1);
    string->ownsChars = false;
  }
#ifndef COPYING_GC
  FREE(ObjString, string);
#endif
#elif !defined(COPYING_GC)
  reallocate(string, sizeof(ObjString) + string->length + 1, 0);
#endif
}

static void printFunction(ObjFunction* function) {
  if (function->name == NULL) {
    printf("<script>");
    return;
  }
  printf("<fn %.*s>", function->name->length, function->name->chars);
}

void printObject(Value value) {
  switch (OBJ_TYPE(value)) {
    case OBJ_CLOSURE:
      printFunction(AS_CLOSURE(value)->function);
      break;
    case OBJ_FUNCTION:
      printFunction(AS_FUNCTION(value));
      break;
    case OBJ_NATIVE:
      printf("<native fn>");
      break;
    case OBJ_STRING:
      printf("%.*s", AS_STRING(value)->length, AS_CSTRING(value));
      break;
    case OBJ_UPVALUE:
      printf("upvalue");
      break;
  }
}
