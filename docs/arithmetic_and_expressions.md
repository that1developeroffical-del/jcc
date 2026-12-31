# JinX C Documentation

## Arithmetic and Expressions

### Overview

Abbreviations:
* ALU means Arithmetic Logic Unit, the part of the microprocessor responsible for executing arithmetic instructions (operations and operands).
* ACC means Accumulator, a register responsible for storing the result of arithmetic processes in the ALU.

Arithmetic and expressions are all mathematical calculations with computers and their hardware, in particular with the tasks of the ALU and ACC.

### Operators

Evaluates logic on a number to give a result, for instance, changing it by a certain value or comparing it to another number.

### Fundamentals

#### Arithmetic (changes values)
`+` (plus) to add.
`-` (minus) to subtract.
`*` (multiply) to multiply.
`/` (division) to divide.
`%` (modulus) to divide and return the value of the remainder.
`^` (exponent) to raise the number to a power.
`<<` (bitwise left shift) to multiply by a power of 2.
`>>` (bitwise right shift) to divide by a power of 2.
`&` (bitwise and) to compare each bit of two numbers and return a new number with `1`s where both bits are `1`.
`|` (bitwise or) to compare each bit of two numbers and return a new number with `1`s where at least one bit is `1`.

#### Boolean (returns 0 or 1)
`==` (equal to) to compare two values and returns 1 if they match.
`!=` (not equal to) to compare two values and returns 1 if they do not match.
`>` (greater than) to compare two numbers and returns 1 if the left hand side is greater than the right hand side.
`<` (less than) to compare two numbers and returns 1 if the right hand side is greater than the left hand side.
`&&` (and) to compare two boolean values and returns 1 if they are both 1.
`||` (or) to compare two boolean values and returns 1 if at least one of them is 1.
`!` (not) to flip a boolean value from 1 to 0 or 0 to 1.

### Algebra

Calculations are left-associative, meaning they are done from left to right.

Variables can be substituted into expressions as part of the calculation.
```cpp
x = u + 1;
// or more concretely in a real world example,
x = 6^3 * y + 1;
```

Operator precedence can also apply using the rules of **Brackets Exponents Division Multiplication Addition Subtraction**, as shown below.
```cpp
x = u * (2 + 1);
```

**You cannot omit the multiplication operator `*` as you would in mathematics with algebra (e.g. `x = 2(5)`, which gives a compile-time error)**
