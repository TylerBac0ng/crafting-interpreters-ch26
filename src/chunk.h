#ifndef clox_chunk_h
#define clox_chunk_h

#include "common.h"
#include "value.h"

// With MINIMAL_INSTRUCTIONS (18.1), the instructions the compiler can do
// without are left out of the enum, so any code that still uses them fails
// to compile.
typedef enum {
  OP_CONSTANT,
#ifndef MINIMAL_INSTRUCTIONS
  OP_NIL,
  OP_TRUE,
  OP_FALSE,
#endif
  OP_EQUAL,
#ifndef MINIMAL_INSTRUCTIONS
  OP_GREATER,
#endif
  OP_LESS,
#ifndef MINIMAL_INSTRUCTIONS
  // Single instructions for !=, >= and <= (18.2).
  OP_NOT_EQUAL,
  OP_GREATER_EQUAL,
  OP_LESS_EQUAL,
#endif
  OP_ADD,
#ifndef MINIMAL_INSTRUCTIONS
  OP_SUBTRACT,
#endif
  OP_MULTIPLY,
  OP_DIVIDE,
  OP_NOT,
#ifndef MINIMAL_INSTRUCTIONS
  OP_NEGATE,
#endif
  // For the conditional operator (17.3).
  OP_POP,
  // 23.1: pushes a copy of the top of the stack.
  OP_DUP,
  // 22.4: the _LONG versions have a two byte slot, for locals past 256.
  OP_GET_LOCAL,
  OP_SET_LOCAL,
  OP_GET_LOCAL_LONG,
  OP_SET_LOCAL_LONG,
  // Chapter 25. The operand of OP_GET_UPVALUE and OP_SET_UPVALUE is one
  // byte, so a function can have up to 256 upvalues.
  OP_GET_UPVALUE,
  OP_SET_UPVALUE,
  OP_PRINT,
  // By default the operand of these is a two byte slot number (21.2). With
  // GLOBAL_TABLE it is a one byte constant holding the variable's name.
  OP_DEFINE_GLOBAL,
  OP_GET_GLOBAL,
  OP_SET_GLOBAL,
  OP_JUMP,
  OP_JUMP_IF_FALSE,
  OP_LOOP,
  OP_CALL,
  // A one byte constant, then for each upvalue an isLocal byte and a two
  // byte index, since a captured local can be past slot 255 (22.4).
  OP_CLOSURE,
  OP_CLOSE_UPVALUE,
  // 25.2: closes the upvalues for the local in a two byte slot, but leaves
  // it on the stack. A for loop does this at the end of each iteration, so
  // the next one gets a new variable.
  OP_CLOSE_LOCAL,
  OP_RETURN,
} OpCode;

typedef struct {
  int count;
  int capacity;
  uint8_t* code;
  int* lines;
  ValueArray constants;
} Chunk;

void initChunk(Chunk* chunk);
void freeChunk(Chunk* chunk);
void writeChunk(Chunk* chunk, uint8_t byte, int line);
int addConstant(Chunk* chunk, Value value);

#endif
