#ifndef clox_memory_h
#define clox_memory_h

#include "common.h"
#include "object.h"
#include "table.h"

#define ALLOCATE(type, count) \
    (type*)reallocate(NULL, 0, sizeof(type) * (count))

#define FREE(type, pointer) reallocate(pointer, sizeof(type), 0)

#define GROW_CAPACITY(capacity) \
    ((capacity) < 8 ? 8 : (capacity) * 2)

#define GROW_ARRAY(type, pointer, oldCount, newCount) \
    (type*)reallocate(pointer, sizeof(type) * (oldCount), \
        sizeof(type) * (newCount))

#define FREE_ARRAY(type, pointer, oldCount) \
    reallocate(pointer, sizeof(type) * (oldCount), 0)

void* reallocate(void* pointer, size_t oldSize, size_t newSize);

// Marks a root or a field. They take the address of the reference, not the
// reference itself, so the copying collector (26.3) can update it when the
// object moves. The mark-sweep collector only reads it.
void markObject(Obj** object);
void markValue(Value* value);
void markArray(ValueArray* array);
#define MARK_OBJECT(field) markObject((Obj**)&(field))

// For a weak reference: true if the object survived the collection that is
// running, and with COPYING_GC it also updates the reference.
bool survives(Obj** object);

// A table that C code owns can be made a root, so the collector keeps its
// keys and values alive (and updates them when they move). The tests use it.
void addRootTable(Table* table);
void removeRootTable(Table* table);

void collectGarbage();
void freeObjects();

#ifdef COPYING_GC
// 26.3: memory for a new object from the current semispace.
void* heapAllocate(size_t size);
#else
// 26.2: the value of the mark bit that means "marked" in this collection. It
// flips after each sweep, so the sweep doesn't have to clear the bits. With
// CLEAR_MARKS it is always true and the sweep clears them, as in the book.
extern bool liveMark;
#endif

// How many blocks reallocate() has handed out, how many bytes are in use
// now, and how many collections have run. The tests and benchmarks use
// these.
extern size_t allocationCount;
extern size_t bytesAllocated;
extern size_t gcCount;

#endif
