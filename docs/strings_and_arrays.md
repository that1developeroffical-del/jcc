# JinX C Documentation

## Strings and Arrays

### Overview

An array is a consecutive collection of values starting from index 0 to the size of that array - 1.
A string is an array of `char`.

### Arrays

To declare an array, you must use `new`, using the following format:
```cpp
new T x[n] <- v;
```
Where T is the datatype, x is the identifier, n is the size of the array, and v is the collection of values associated with T.

You can initialise an array using `nil` or values in curly braces separated by commas.

```
new int Integers[4] <- nil;
// or with predefined values
new real Numbers[4] <- {1.0, 2.0, 3.0, 4.0};
```

In LLVM IR, the array decays into a pointer of type T. Do not worry about this behaviour in the high-level source code as there are no explicit pointers to alias and dereference. 

Only one-dimensional arrays can be defined in the language. To have multi-dimensional arrays in your code, you can use a compile-time generic, structure, or class, all of which we will discuss in detail later.

You can access elements of an array using an index and use assignment to change the value stored at that index.

```cpp
x[index] = u;
```

An array is considered a variable. Do not forget to delete it after use.

### Strings

To declare a string, use the following format:
```cpp
new char x[n] <- v;
```

You could initialise a string with predefined values like this,
```cpp
new char x[4] <- {'a', 'b', 'c', 'd'}; // how the array really looks
// or write the string as text in double quotes, much more readable
new char x[4] <- "abcd";
```

All strings secretly contain an extra byte in LLVM IR because they are null-terminated. In JinX C, an array capable of holding large values will terminate upon the first `nil` value after all existing values in consecutive order (e.g. `new char x[1024] <- {'a', 'b', 'c', nil, nil, nil, ...};` will return `"abc"` if displayed using `ostream`). Therefore, it is nil-terminated and the `nil` value at that position is replaced with `\0`.

There are no built-in string functions to manipulate them, as the programmer will be expected to create their own algorithms to do so. Some useful methods to consider writing are `StringCompare(const nocopy max char a[n], const nocopy max char b[n])`, `StringLength(const nocopy max char a[n])`, `StringToUpper(nocopy max char a[n])`, `StringToLower(nocopy max char a[n])`, and `Substring(const nocopy max char a[n], int Position, int Length)`.
