#ifndef clox_table_h
#define clox_table_h

#include "common.h"
#include "value.h"

// 20.1: keys are any Value. An empty bucket has an EMPTY_VAL key and a nil
// value, and a tombstone has an EMPTY_VAL key and a true value.
typedef struct {
  Value key;
  Value value;
} Entry;

typedef struct {
  int count; // Live entries plus tombstones.
  int tombstones;
  int capacity;
  Entry* entries;
} Table;

void initTable(Table* table);
void freeTable(Table* table);
bool tableGet(Table* table, Value key, Value* value);
bool tableSet(Table* table, Value key, Value value);
bool tableDelete(Table* table, Value key);
void tableAddAll(Table* from, Table* to);
ObjString* tableFindString(Table* table, const char* chars, int length,
                           uint32_t hash);
uint32_t hashValue(Value value);
// Chapter 26: marks every key and value, and removes the keys that didn't
// survive a collection (for the weak table of interned strings).
void markTable(Table* table);
void tableRemoveWhite(Table* table);

#endif
