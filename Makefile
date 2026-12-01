CC ?= cc
CFLAGS ?= -std=c99 -Wall -O2

build/clox: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) src/*.c -o $@ -lm

# The reduced instruction set from 18.1.
minimal: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DMINIMAL_INSTRUCTIONS src/*.c -o build/clox-minimal -lm

# Strings that point at the source (19.2).
constant: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DCONSTANT_STRINGS src/*.c -o build/clox-constant -lm

# The book's hash table of globals, with reused constants (21.1).
table: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DGLOBAL_TABLE src/*.c -o build/clox-table -lm

# The compiler finds locals with a hash table (22.1).
hashlocal: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DLOCAL_HASH src/*.c -o build/clox-hashlocal -lm

# The book's run(), which reads the ip through the current frame (24.1).
frameip: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DFRAME_IP src/*.c -o build/clox-frameip -lm

# Prints the bytecode, then the stack and each instruction as it runs.
trace: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DDEBUG_PRINT_CODE -DDEBUG_TRACE_EXECUTION src/*.c -o build/clox-trace -lm

# Every function is wrapped in a closure, as in the book (25.1).
closure: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DALWAYS_CLOSURE src/*.c -o build/clox-closure -lm

# The book's object header and mark bits (26.1, 26.2).
bookgc: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DBOOK_OBJ_HEADER -DCLEAR_MARKS src/*.c -o build/clox-bookgc -lm

# Cheney's copying collector (26.3).
copying: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DCOPYING_GC src/*.c -o build/clox-copying -lm

# Collects before every allocation, and prints each collection.
stress: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DDEBUG_STRESS_GC -DDEBUG_LOG_GC src/*.c -o build/clox-stress -lm

# Prints each call to the parsing functions (17.1).
parse-trace: src/*.c src/*.h
	mkdir -p build
	$(CC) $(CFLAGS) -DDEBUG_TRACE_PARSE src/*.c -o build/clox-parse-trace -lm

test:
	./run_tests.sh

# The benchmarks for 20.3, 21.1, 21.2, 22.1, 24.1, 24.3, 25.1 and 26.
bench:
	./bench/run.sh

clean:
	rm -rf build

.PHONY: minimal constant table hashlocal frameip closure bookgc copying stress trace parse-trace test bench clean
