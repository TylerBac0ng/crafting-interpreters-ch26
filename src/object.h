#ifndef clox_object_h
#define clox_object_h

#include "common.h"
#include "chunk.h"
#include "value.h"

#define OBJ_TYPE(value)   (objType(AS_OBJ(value)))

#define IS_CLOSURE(value)  isObjType(value, OBJ_CLOSURE)
#define IS_FUNCTION(value) isObjType(value, OBJ_FUNCTION)
#define IS_NATIVE(value)   isObjType(value, OBJ_NATIVE)
#define IS_STRING(value)   isObjType(value, OBJ_STRING)

#define AS_CLOSURE(value)  ((ObjClosure*)AS_OBJ(value))
#define AS_FUNCTION(value) ((ObjFunction*)AS_OBJ(value))
#define AS_NATIVE(value)   ((ObjNative*)AS_OBJ(value))
#define AS_STRING(value)  ((ObjString*)AS_OBJ(value))
#define AS_CSTRING(value) (((ObjString*)AS_OBJ(value))->chars)

typedef enum {
  OBJ_CLOSURE,
  OBJ_FUNCTION,
  OBJ_NATIVE,
  OBJ_STRING,
  OBJ_UPVALUE,
} ObjType;

#ifdef BOOK_OBJ_HEADER
// The book's header: 4 bytes of type, 1 of isMarked, 3 of padding and an 8
// byte pointer, so 16 bytes on a 64-bit machine.
struct Obj {
  ObjType type;
  bool isMarked;
  struct Obj* next;
};

static inline ObjType objType(Obj* object) { return object->type; }
static inline Obj* objNext(Obj* object) { return object->next; }
static inline bool objMarkBit(Obj* object) { return object->isMarked; }
static inline void initObjHeader(Obj* object, ObjType type, Obj* next,
                                 bool mark) {
  object->type = type;
  object->isMarked = mark;
  object->next = next;
}
static inline void objSetNext(Obj* object, Obj* next) { object->next = next; }
static inline void objSetMarkBit(Obj* object, bool mark) {
  object->isMarked = mark;
}
#else
// 26.1: the whole header in 8 bytes. User space pointers on x86-64 and
// arm64 fit in the low 48 bits, so those hold next, bits 48 to 55 hold the
// type and bit 56 is the mark bit. allocateObject() checks the 48 bits.
// With COPYING_GC (26.3) the pointer bits hold the forwarding address and
// the mark bit says the object was copied.
struct Obj {
  uint64_t header;
};

#define OBJ_POINTER_MASK ((UINT64_C(1) << 48) - 1)
#define OBJ_MARK_BIT (UINT64_C(1) << 56)

static inline ObjType objType(Obj* object) {
  return (ObjType)((object->header >> 48) & 0xff);
}
static inline Obj* objNext(Obj* object) {
  return (Obj*)(uintptr_t)(object->header & OBJ_POINTER_MASK);
}
static inline bool objMarkBit(Obj* object) {
  return (object->header & OBJ_MARK_BIT) != 0;
}
static inline void initObjHeader(Obj* object, ObjType type, Obj* next,
                                 bool mark) {
  object->header = (uint64_t)(uintptr_t)next | ((uint64_t)type << 48) |
                   (mark ? OBJ_MARK_BIT : 0);
}
static inline void objSetNext(Obj* object, Obj* next) {
  object->header = (object->header & ~OBJ_POINTER_MASK) |
                   (uint64_t)(uintptr_t)next;
}
static inline void objSetMarkBit(Obj* object, bool mark) {
  object->header = mark ? object->header | OBJ_MARK_BIT
                        : object->header & ~OBJ_MARK_BIT;
}
#endif

typedef struct {
  Obj obj;
  int arity;
  int upvalueCount;
  Chunk chunk;
  ObjString* name;
} ObjFunction;

// 24.3: a native reports a runtime error by calling nativeError(), which
// returns EMPTY_VAL, and returning that. Lox values are never empty, so the
// VM can tell an error from any real result.
typedef Value (*NativeFn)(int argCount, Value* args);

typedef struct {
  Obj obj;
  NativeFn function;
  // 24.2: how many arguments it takes.
  int arity;
  const char* name;
} ObjNative;

typedef struct ObjUpvalue {
  Obj obj;
  Value* location;
  Value closed;
  struct ObjUpvalue* next;
} ObjUpvalue;

// 25.1: by default only a function with upvalues is wrapped in one of these.
// A function without any is called directly. With ALWAYS_CLOSURE every
// function is wrapped, as in the book.
typedef struct {
  Obj obj;
  ObjFunction* function;
  ObjUpvalue** upvalues;
  int upvalueCount;
} ObjClosure;

// 19.1: by default the characters are a flexible array member, stored right
// after the header in the same allocation.
//
// 19.2: with CONSTANT_STRINGS, chars is a pointer, and a string either owns
// the array it points to or points into the source code. Those characters
// aren't terminated, so always print them with "%.*s" and the length.
struct ObjString {
  Obj obj;
  int length;
  uint32_t hash;
#ifdef CONSTANT_STRINGS
  bool ownsChars;
  const char* chars;
#else
  char chars[];
#endif
};

// Allocates a string with room for length characters. The caller writes them
// to stringBuffer(), then must call finishString().
ObjClosure* newClosure(ObjFunction* function);
ObjFunction* newFunction();
ObjNative* newNative(NativeFn function, int arity, const char* name);

ObjUpvalue* newUpvalue(Value* slot);

ObjString* makeString(int length);
char* stringBuffer(ObjString* string);
// Terminates, hashes and interns the string. If an equal string already
// exists, this frees the new one and returns the old one.
ObjString* finishString(ObjString* string);

ObjString* copyString(const char* chars, int length);
// The string for a literal or identifier in the source. With CONSTANT_STRINGS
// it points at the source, which must outlive the VM (see keepSource()).
ObjString* literalString(const char* chars, int length);
void freeString(ObjString* string);
void printObject(Value value);

static inline bool isObjType(Value value, ObjType type) {
  return IS_OBJ(value) && objType(AS_OBJ(value)) == type;
}

#endif
