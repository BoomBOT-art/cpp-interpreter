# C++ Interpreter

A small programming language and its tree-walking interpreter, written from scratch in C++17.

## Build and run

    cmake -S . -B build
    cmake --build build
    ./build/interpreter examples/fibonacci.txt   # run a file
    ./build/interpreter                          # REPL

With Visual Studio the program is `build\Debug\interpreter.exe`.

## Language

```
let name = "Asha";                 // variables: numbers, strings, booleans, null
if (name != null) print(name); else print("none");
for (let i = 0; i < 3; i = i + 1) print(i);   // also: while, break, continue
fun add(a, b) { return a + b; }    // functions, recursion, closures
let list = [1, 2, 3];              // arrays
list[0] = add(list[1], list[2]);
```

- Operators: `+ - * / %`, `== != < <= > >=`, `! && ||`
- Only `false` and `null` count as false. `&&` and `||` return one of their operands.
- Built-ins: `input()`, `num(x)`, `str(x)`, `len(x)`, `push(a, x)`, `pop(a)`, `clock()`

## Structure

| File | Role |
|---|---|
| `src/lexer.hpp` | Source to tokens |
| `src/ast.hpp` | Syntax tree node types |
| `src/parser.hpp` | Tokens to tree |
| `src/interpreter.hpp` | Values, environment, execution |
| `src/main.cpp` | File mode and REPL |

## Tests

    bash tests/run_tests.sh

## Known limitations

- No resolver pass: a function can see a variable declared later in its enclosing scope.
- Memory is reference-counted, so cycles (such as closures stored in their own scope) are not freed until exit.
- Call depth is limited to 1000.
