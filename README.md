# Crafting Interpreters — Chapter 26 Challenges

Solutions to the end-of-chapter challenges from [_Crafting Interpreters_](https://craftinginterpreters.com/) by Robert Nystrom, chapter **26 ([Garbage Collection](https://craftinginterpreters.com/garbage-collection.html))**. This is clox, the bytecode virtual machine in C. It has the complete code through chapter 26. I built it on my [chapter 25 solutions](https://github.com/TylerBac0ng/crafting-interpreters-ch25).

## Build and run

```sh
make                  # builds build/clox (a REPL, or pass a file)
make bookgc           # build/clox-bookgc, the book's header and mark bits (26.1, 26.2)
make copying          # build/clox-copying, Cheney's copying collector (26.3)
make stress           # build/clox-stress, collects before every allocation and logs it
./run_tests.sh        # runs the tests in all eleven builds
make bench            # the benchmarks, including bench/gc_bench.c for chapter 26
build/clox examples/vectors.lox
```

The builds from chapters 18 to 25 (`minimal`, `constant`, `table`,
`hashlocal`, `frameip`, `closure`) are also available.

## Chapter 26 — Garbage Collection

1. **An 8 byte header.** On a 64-bit machine, the book's `Obj` header is 16
   bytes (4 type, 1 mark, 3 padding, 8 next). My header is one `uint64_t`.
   The low 48 bits hold `next`. Bits 48–55 hold the type. Bit 56 holds the
   mark bit. Small inline accessors in `object.h` read and write these
   fields. `-DBOOK_OBJ_HEADER` builds the book's version.
2. **No clearing of mark bits.** The sweep does not clear the bit of each
   live object. Instead, the meaning of the bit changes after each
   collection (`liveMark` in `memory.c`). A new object starts with the bit
   that now means "unmarked". `-DCLEAR_MARKS` builds the book's version.
3. **Cheney's copying collector.** `-DCOPYING_GC` replaces mark-sweep with a
   semispace collector. It uses bump allocation and a breadth-first copy.
   The old header holds the forwarding address. The mark functions take the
   address of each reference (`Obj**`, `Value*`). Thus, the two collectors
   use the same root code and tracing code.

The `stress` and `copystress` test builds do a collection before each
allocation. With AddressSanitizer, these builds find a missing root. With the
copying collector, they also find a pointer that was not updated after its
object moved, because each collection frees the old semispace.

## Files changed from my chapter 25 code

| File | Change |
|---|---|
| `memory.h`, `memory.c` | The book's mark-sweep collector, with roots, tracing and a gray stack; flipped mark bits (26.2); the copying collector (26.3); `addRootTable()` for tables that C code owns |
| `object.h`, `object.c` | The 8 byte header and its accessors (26.1); new objects start unmarked; a new string stays on the stack while the VM interns it |
| `table.h`, `table.c` | `markTable()` and `tableRemoveWhite()`, from the book |
| `vm.h`, `vm.c` | `nextGC`; `push()` stores the value before it makes the stack larger, so the value is a root; temporary values stay on the stack during an allocation, and the code reads them again after it (26.3) |
| `compiler.h`, `compiler.c` | `markCompilerRoots()`, which also marks my hash table of locals (22.1), constant names (21.1) and new `const` globals (22.3) |
| `natives.c` | `str()`, `error()` and `substr()` read their arguments again after an allocation (26.3) |
| `common.h`, `Makefile`, `run_tests.sh` | The new options and the `bookgc`, `copying`, `stress` and `copystress` builds |

## Tests

`./run_tests.sh` builds each program in `tests/`, runs it, and compares its
output with its `.expected` file. It does this in eleven builds: default,
minimal, constant, table, hashlocal, frameip, closure, bookgc, copying, stress
and copystress. If a test has a `<name>.<build>.expected` file, the script
uses that file. The script also runs each program in `examples/` with clox.
All 220 checks pass with `SANITIZE="-fsanitize=address,undefined -g"`.

The new test is `tests/ch26_gc.c`. It checks these items:

- Live objects stay alive through many collections.
- The collector frees garbage.
- The string table is weak.
- A program starts collections automatically while closures are open.
- `freeVM()` frees all the memory.

The expected output of older tests changed in two places:

- `sizeof(ObjString)` is 8 bytes smaller (26.1).
- `reallocate()` does not count the free of a NULL array as an allocation.
  Thus, in the closure build, a closure with no upvalues is 1 allocation,
  not 2.
