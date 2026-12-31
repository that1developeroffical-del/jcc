# JinX C Documentation

## Variables and Containers

### Overview
A variable is a stored value in RAM that can change.

They have a datatype and a value associated with that datatype.

### Datatypes

Abbreviations: 
* FPU means Floating Point Unit, the hardware responsible for storing floating point numbers.
* LLVM IR means LLVM Intermediate Representation, the middle-end assembly language used to bridge the high-level source code understood by humans and the low-level machine code interpreted by machines.
* `...` is used as a miscellaneous substitution for extra information.

Primitive datatypes in the language are:
#### Fundamentals
* `int` (4 bytes) which is `i32` in LLVM IR
* `real` (8 bytes) which is a fixed point number storing an integer whole part and integer fractional part contiguously (does not lose precision, but has limited precision)
* `float` (4 bytes) which is a 32-bit FPU decimal (sometimes referred to as a `single` by convention)
* `double` (8 bytes) which is a 64-bit FPU decimal
* `char` (1 byte) which is **not** implicitly converted to an `int8_t`.
* `char[]` (n bytes) which is an array of `char` (we will go into depth about arrays later)

There are also different integer sizes suited for different sizes of hardware, hence different integer types:
#### Signed Types (supports negative numbers)
* `int8_t` (1 byte) has values from -128 to 127
* `int16_t` (2 bytes) has values from -32,768 to 32,767
* `int32_t` (4 bytes) has values from -2,147,483,648 to 2,147,483,647
* `int64_t` (8 bytes) has values from -9,223,372,036,854,775,808 to 9,223,372,036,854,775,807
#### Unsigned Types (only positive numbers)
* `uint8_t` (1 byte) has values from 0 to 255
* `uint16_t` (2 bytes) has values from 0 to 65,535
* `uint32_t` (4 bytes) has values from 0 to 4,294,967,295
* `uint64_t` (8 bytes) has values from 0 to 18,446,744,073,709,551,615

#### Hardware
* `thread_t` which is a hardware execution thread
* `mprocessor_t` which is a generic microprocessor
* `pstore_t` which is a generic primary storage device
* `sstore_t` which is a generic secondary storage device
* `monitor_t` which is a generic output display device or framebuffer
* `spk_t` which is a generic output audio device
* `camera_t` which is a generic input optical device
* `mic_t` which is a generic input microphone device
* `kb_t` which is a generic input keyboard device
* `nic_t` which is a generic network interface card
* `port_t` which is a generic input and output port, without specifying whether it requires serial or parallel transmission
* `sport_t` which is a generic serial input and output port
* `pport_t` which is a generic parallel input and output port
* `dma_t` which is a direct memory access controller device
* `bus_t` which is a generic hardware communication bus
* `intrr_ctrl_t` which is a generic interrupt controller
* `clock_t` which is a generic hardware timer


### Object Lifecycle
Every piece of data used to communicate with the program, whether it be input or output, has a temporary lifetime. Variables represent this model clearly as RAM constantly requires updating and transferring data to other parts of the computer. Therefore, declaring a variable comes with a cost of managing it, how it interacts with the program, and the hardware used to store it. Afterwards, the variable is removed to avoid memory leaks.

### Variables
To declare a variable, you must use `new`, using the following format:

```cpp
new T x <- v;
```

Where T is the datatype, x is the identifier and v is the value associated with T.

`<-` is the initialisation operator. When a variable is declared, it must be initialised with some value. 
`nil` is a substitution for when the variable may not hold a value. It can only be given during initialisation when the program is uncertain, unless the variable uses a container (e.g. ```optional<T>```)

To assign is to change the variable's value using `=`.

```cpp
x = u;
```

Variables can be referenced in expressions, for instance:

```cpp
ostream << int << MyNumber;
MyNumber = MyNumber + 1; // increments MyNumber's value by 1
```

Good practice will teach you to delete your variables as soon as you are done using them. Not deleting them when it is too late (e.g. out of scope) can cause issues and generate compile-time errors.

To delete a variable, you must use `delete`, using the following format:

```cpp
delete x;
```

### Containers
Containers are compile-time generics natively understood by the compiler, adopted for specialised tasks (e.g. file loading). They require the experimental compiler extension ```--import-stdfn```, which enable `reserve<T>` and `variant<T, ...>`.

`reserve<T>` is a chunked, pass by reference file/stream reader.
`variant<T, ...>` is a tagged union with automatic 8-byte alignment and deterministic destructor cleanup.

Both containers support built-in methods:
| Method | Signature | Description |
| :--- | :--- | :--- |
| `HasNext` | `bool HasNext()` | Checks if unread elements remain in the buffer; automatically refills the internal chunk buffer from the stream via `jinx_reserve_refill` if exhausted. |
| `Next` | `T Next()` | Loads and returns the next element of type `T` from the current chunk and advances the read position. |
| `NextChunk` | `T[] NextChunk()` | Returns a slice (`{T*, int64_t}`) of all remaining unread elements in the current chunk and advances the position to the end of the chunk. |
| `Close` | `int Close()` | Closes the underlying stream handle via `jinx_reserve_close` and resets the handle pointer to null. |

#### `variant<T, ...>` Methods

| Method | Signature | Description |
| :--- | :--- | :--- |
| `Tag` | `uint8_t Tag()` | Returns the zero-based `uint8_t` tag index of the currently active type (`255` when uninitialized). |
| `Set` | `void Set(U value)` | Runs cleanup (`EmitVariantCleanup`) on the previously active value, updates the tag index, and stores `value` of type `U` (where `U` is one of the variant's listed types). |
| `Is<U>` | `bool Is<U>()` | Returns `true` if the active tag matches the listed variant type `U`. |
| `Get<U>` | `U Get<U>()` | Loads and returns the stored value as type `U` if the active tag matches `U`, or returns a zero/null value of type `U` otherwise. |
