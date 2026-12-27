# Ember

Ember is a small, dynamically typed scripting language written in C++20. It is a
C++ take on *clox*, the bytecode interpreter from
[Crafting Interpreters](https://craftinginterpreters.com/): source code is
compiled to bytecode, which runs on a stack-based virtual machine.

> **Status: early development.** Ember can't run programs yet. The bytecode
> container is in place, but there is no scanner, compiler or execution loop.
> The `ember` executable accepts any input, does nothing with it and reports
> success.

## Progress

| Component | State |
| --- | --- |
| Dynamic array (`DynArray<T>`) and `reallocate` | Done, unit tested |
| Bytecode chunk (code, line numbers, constants) | Done, unit tested |
| Command line: REPL, file runner, exit codes | Done, waiting for a working VM |
| Script test runner | Done, no `.ember` tests yet |
| Disassembler | Declared, not implemented |
| VM stack and execution loop | Declared, not implemented |
| Scanner and compiler | Not started |
| Control flow, functions, closures, classes | Not started |
| Garbage collector | Not started |

## Building

You need CMake 3.20 or newer and GCC or Clang with C++20 support. Python 3 is
optional and is used for the script tests. The build uses GCC/Clang flags, so
MSVC is not supported; on Windows, build inside WSL.

```sh
cmake -S . -B build
cmake --build build
```

The default is a Debug build with AddressSanitizer and
UndefinedBehaviorSanitizer enabled. For an optimized build:

```sh
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
```

### Debug options

These CMake options are defined, but nothing in the code uses them yet.

| Option | Intended effect |
| --- | --- |
| `-DEMBER_TRACE=ON` | Print each instruction and the stack as it runs |
| `-DEMBER_STRESS_GC=ON` | Run the garbage collector on every allocation |
| `-DEMBER_LOG_GC=ON` | Log garbage collector activity |

## Usage

```sh
./build/ember                # start the REPL (Ctrl-D to exit)
./build/ember script.ember   # run a file
```

| Exit code | Meaning |
| --- | --- |
| 0 | Success |
| 64 | Wrong command-line usage |
| 65 | Compile error |
| 70 | Runtime error |
| 74 | Could not read the file |

Codes 65 and 70 are reserved until the compiler and VM exist.

## Testing

```sh
ctest --test-dir build --output-on-failure
```

This runs two kinds of tests:

- **Unit tests**: each `tests/unit/test_*.cpp` file is built as its own
  executable and picked up automatically.
- **Script tests**: `tests/run_tests.py` runs every `.ember` file under `tests/`
  and compares the result with comments in the script:

  ```
  print 1 + 2;    // expect: 3
  print nope;     // expect runtime error: Undefined variable 'nope'.
  var a = ;       // Error at ';': Expect expression.
  ```

  A script can expect compile errors or a runtime error, but not both. Put
  `// skip` anywhere in a file to skip it.

## How it works

A `Chunk` holds one piece of compiled code in three arrays: the bytecode, the
source line of each byte, and the constants. Each opcode is one byte.
`Constant` is followed by a one-byte index into the constants array.

For example, `-((1.2 + 3.4) / 5.6)` is encoded as:

```
Constant 0    // 1.2
Constant 1    // 3.4
Add
Constant 2    // 5.6
Divide
Negate
Return
```

For now, every value is a `double`.

## Project layout

```
src/
  main.cpp           command line: REPL and file runner
  common.hpp         limits and exit codes
  memory.hpp/.cpp    reallocate() and DynArray<T>
  value.hpp          the Value type
  opcodes.hpp        the instruction set
  chunk.hpp/.cpp     bytecode container
  debug.hpp/.cpp     disassembler (not implemented)
  vm.hpp/.cpp        virtual machine (stub)
tests/
  run_tests.py       script test runner
  unit/              C++ unit tests
  expressions/, control_flow/, functions/, closures/, classes/
                     script tests (empty for now)
```
