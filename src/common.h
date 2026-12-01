#ifndef clox_common_h
#define clox_common_h

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Debugging flags, passed with -D (see the Makefile):
//   DEBUG_PRINT_CODE        disassemble each chunk after compiling it
//   DEBUG_TRACE_EXECUTION   print the stack and each instruction as it runs
//   DEBUG_TRACE_PARSE       print each parsing function call (17.1)
//   DEBUG_STRESS_GC         collect before every allocation (chapter 26)
//   DEBUG_LOG_GC            print a line for each collection
//
// Build options, also passed with -D:
//   MINIMAL_INSTRUCTIONS  the reduced instruction set (18.1)
//   CONSTANT_STRINGS      strings that point at the source (19.2), instead of
//                         flexible array members (19.1)
//   GLOBAL_TABLE          the book's hash table of globals, with the constant
//                         reuse from 21.1, instead of indexed slots (21.2)
//   NO_CONSTANT_DEDUP     with GLOBAL_TABLE, turns off 21.1 (for benchmarks)
//   LOCAL_HASH            the compiler finds locals with a hash table (22.1)
//                         instead of the book's linear scan
//   FRAME_IP              run() reads the ip through the current frame, as
//                         in the book, instead of a local variable (24.1)
//   UNCHECKED_NATIVES     native calls skip the arity check (24.2) and the
//                         error check (24.3), as in the book (for benchmarks)
//   ALWAYS_CLOSURE        every function is wrapped in an ObjClosure, as in
//                         the book, instead of only the ones with upvalues
//                         (25.1)
//   BOOK_OBJ_HEADER       the book's 16 byte object header, instead of the
//                         8 byte one (26.1)
//   CLEAR_MARKS           the sweep clears each live object's mark bit, as
//                         in the book, instead of flipping what the bit
//                         means after each collection (26.2)
//   COPYING_GC            Cheney's copying collector instead of mark-sweep
//                         (26.3)
//   LUA_DOUBLE_HASH       Lua's hash for numbers (for benchmarks, see table.c)
//   BOOK_TABLE_GROWTH     the book's rule for growing, which counts tombstones
//                         (for benchmarks, see tableSet())

#endif
