# Crafting Interpreters — Chapter 26 Challenges

Solutions to the end-of-chapter challenges from [_Crafting Interpreters_](https://craftinginterpreters.com/) by Robert Nystrom, chapter **26 ([Garbage Collection](https://craftinginterpreters.com/garbage-collection.html))**. This is clox, the bytecode virtual machine in C, with the complete code through chapter 26, built on my [chapter 25 solutions](https://github.com/TylerBac0ng/crafting-interpreters-ch25).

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

The older builds from chapters 18 to 25 (`minimal`, `constant`, `table`,
`hashlocal`, `frameip`, `closure`) are still there.

## Chapter 26 — Garbage Collection

1. **An 8 byte header.** The book's `Obj` header is 16 bytes on a 64-bit
   machine (4 type, 1 mark, 3 padding, 8 next). Here it is one `uint64_t`:
   `next` in the low 48 bits, the type in bits 48–55 and the mark bit in
   bit 56. It goes through small inline accessors in `object.h`.
   `-DBOOK_OBJ_HEADER` builds the book's version.
2. **No clearing of mark bits.** Instead of clearing each live object's bit
   in the sweep, the meaning of the bit flips after each collection
   (`liveMark` in `memory.c`). New objects start with the bit that means
   "unmarked" now. `-DCLEAR_MARKS` builds the book's version.
3. **Cheney's copying collector.** `-DCOPYING_GC` replaces mark-sweep with a
   semispace collector: bump allocation, a breadth-first copy, and the
   forwarding address in the old header. The mark functions take the
   address of each reference (`Obj**`, `Value*`), so both collectors share
   one set of root and tracing code.

The `stress` and `copystress` test builds collect before every allocation.
Under AddressSanitizer that catches a missing root, and with the copying
collector also any pointer that wasn't updated after an object moved, since
each collection frees the old semispace.

## Files changed from my chapter 25 code

| File | Change |
|---|---|
| `memory.h`, `memory.c` | The book's mark-sweep collector, with roots, tracing and a gray stack; flipped mark bits (26.2); the copying collector (26.3); `addRootTable()` for tables owned by C code |
| `object.h`, `object.c` | The 8 byte header and its accessors (26.1); objects start unmarked; new strings are kept on the stack while they are interned |
| `table.h`, `table.c` | `markTable()` and `tableRemoveWhite()`, from the book |
| `vm.h`, `vm.c` | `nextGC`; `push()` grows the stack after storing the value, so the value is a root; temporaries stay on the stack while allocating, and are read back from it after (26.3) |
| `compiler.h`, `compiler.c` | `markCompilerRoots()`, which also marks my hash table of locals (22.1), constant names (21.1) and new `const` globals (22.3) |
| `natives.c` | `str()`, `error()` and `substr()` read their arguments again after allocating (26.3) |
| `common.h`, `Makefile`, `run_tests.sh` | The new options and the `bookgc`, `copying`, `stress` and `copystress` builds |

## Tests

`./run_tests.sh` builds every program in `tests/`, runs it, and compares its
output with its `.expected` file, in eleven builds: default, minimal,
constant, table, hashlocal, frameip, closure, bookgc, copying, stress and
copystress. A test uses `<name>.<build>.expected` if it has one. It also
runs each program in `examples/` with clox. All 220 checks pass with
`SANITIZE="-fsanitize=address,undefined -g"`.

The new test is `tests/ch26_gc.c`: live objects survive repeated
collections, garbage is freed, the string table is weak, a program
collects on its own while closures are open, and `freeVM()` frees every byte.
Older expected output changed in two places: `sizeof(ObjString)` is 8 bytes
smaller (26.1), and `reallocate()` no longer counts freeing a NULL array as an
allocation, so a closure with no upvalues in the closure build is 1
allocation, not 2.
