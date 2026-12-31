# JinX C Documentation

## Input and Output

Two fundamental **operator devices** are responsible for the inputs (data coming into the computer) and outputs (data coming out of the computer) of a program. They are `ostream` (short for output stream) and `istream` (short for input stream).

### Output
Often, what actually happens in a computer is that you are appending data. A stream is a record of this information. This is why I use `<<` (bitwise left shift operator) to articulate the behaviour of `ostream` more clearly.

The common format for an output statement is:
```c
ostream << T << x;
```
Where T is the datatype and x is the corresponding value of that datatype.
Examples:
```c
ostream << int << 0;
ostream << char << 'a' << char << 'b' << char << 'c'; // You can chain multiple outputs in one line like this, remember to specify the types before you substitute values!
// In real programs, we need to specify where the output is directed to (which hardware)
// This line below prints "Hello World!" to the screen using a variable named Screen
ostream << monitor_t << Screen << char[] << "Hello World!";
```

### Input
Similarly, the convention applies for `>>` (bitwise right shift operator) for data being entered by the user, directed towards `istream`.

The common format for an input statement is:
```
istream >> T >> x;
```
Changing T changes the type of inputs the user can enter. For instance, `int` will only allow keyboard inputs `0` to `9`, whereas `char` will allow any **single ASCII character** such as `[`, `&`, and `R`.
Examples:
```c
// This line below enters an integer into a variable named Age
istream >> int >> Age;
// You can chain multiple inputs in one like this
// This is an example of entering a unique password using a keyboard
istream >> kb_t >> Keyboard >> int >> Number >> char[4] >> FourCharacters >> wchar8_t >> SpecialCharacter;
```
