# JinX C Documentation

## Compilation Process

The jcc compiler is a single-pass symbol resolution compiler. **This implies function prototypes are currently not supported**.

The process undergoes five consecutive stages, each possessing different responsibilities to translate the high-level source code read by humans into low-level machine code interpreted by computers.

### 1. Tokenisation
An algorithm referred to as a lexer is used to identify and collect known tokens in the written program. Unknown tokens are reported as compile-time errors in the program.

### 2. Parsing
An algorithm referred to as a parser interprets the tokens using the grammar of the language to build an Abstract Syntax Tree. Elements of the program that do not adhere to the syntax are reported as compile-time errors in the program (e.g. no variable declaration in a loop).

### 3. Abstract Syntax Tree
This is a hierarchal representation of the tokens to convey the logical structure of the program.

### 4. Code Generation
An algorithm converts the generated Abstract Syntax Tree of the program into an intermediate representation known as LLVM IR. Compile-time, runtime, and potential linker errors (e.g. undefined symbols) can be caught at this stage.

### 5. Linking
Beforehand, all four stages occur individually for each .jc (and if included,) .jcm file in the whole program. Every file in the program, together with a separate runtime file providing the implementation for fundamental operations such as input and output, are combined into a single file containing the intermediate representation. This is then assembled to produce an executable.

Note: the intermediate representation is aggressively optimised using -O3 and -flto on clang and gcc to eliminate redundancies and minimise algorithmic complexity.
