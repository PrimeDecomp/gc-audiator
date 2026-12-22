# gc-audiator

A small C and C++ compiler for the audio DSP of the GameCube and Wii, built on Clang and LLVM.

Clang reads the source, LLVM optimizes it, and the compiler writes the DSP's instructions directly to a
binary, without assembly in between. The result is correct before it is fast: every variable has a
fixed place in data memory, and little is kept in registers.

## Building

Needs CMake 3.25, a C++23 compiler, and LLVM and Clang 23 with their development files.

```sh
cmake -B build
cmake --build build
ctest --test-dir build
```

With `-DGC_AUDIATOR_STATIC_LLVM=ON` LLVM becomes part of the programs, which then run without it. The
[releases](https://github.com/PrimeDecomp/gc-audiator/releases) are built like that, for Linux on
x86-64.

Tests that run programs need the source of
[gc-dspassembler](https://github.com/PrimeDecomp/gc-dspassembler) beside this folder, or in
`GC_DSPASSEMBLER_DIR`, for Dolphin's DSP interpreter. `tests/fuzz.py build` compares random programs.

## Using

```sh
gc-dspcc mix.cpp -o mix.bin
```

Or with a program in several files:

```sh
gc-dspcc -c main.cpp -o main.o
gc-dspcc -c mix.cpp -o mix.o
gc-dspld main.o mix.o -o mix.bin
```

`gc-audiator` holds all the tools. It runs the one that its file name asks for, or the one named by
its first argument, so `gc-dspcc` and `gc-audiator cc` are the same.

| Program        | Subcommand | Does                                       |
| -------------- | ---------- | ------------------------------------------ |
| `gc-dspcc`     | `cc`       | Compiles to objects or a DSP program       |
| `gc-dspld`     | `ld`       | Links objects and libraries to a program   |
| `gc-dspar`     | `ar`       | Puts objects into a library                |
| `gc-dspranlib` | `ranlib`   | Writes the index of a library again        |
| `gc-dspobjcopy` | `objcopy` | Converts a linked ELF file to a raw binary |
| `gc-dspir`     | `ir`       | Shows the LLVM IR of a source              |

Objects are ELF files with DSP instructions, which tools such as `readelf` can show.
[Object.hpp](include/DspCompiler/Object.hpp) describes their sections and relocations. The linker
places functions and variables, gives interrupt handlers their own copies of functions that other code
uses too, and leaves out what nothing uses. Libraries are ordinary archives, and work with other `ar`
and `ranlib` programs that accept any ELF file.

To see what the compiler works with, `gc-dspir mix.cpp` prints the optimized LLVM IR, and
`gc-dspcc -save-ir` also writes it to a `.ll` file for each source while it compiles.

Programs are raw big-endian words that start at `0x10`. They set up global variables, run `main` and
halt; that code is in the SDK's library, in [Startup.c](sdk/src/Startup.c).

Beside `mix.bin`, linking writes `mix.elf`, the same program with its symbols, and `mix.map`, a table of
what is where. With `-o mix.elf` there is no raw binary, and `gc-dspobjcopy mix.elf mix.bin` makes it.
In ELF files, addresses are in bytes and data memory is at `0x800000`.

With each program comes a header for C, C++ and assembly that says where everything is, here
`mix.bin.h`, or what `-header` names. For the code that loads the program, it has the entry, size,
memory map and shared data memory; it also has the vectors, handlers, functions and variables:

```c
#define MIX_ENTRY 0x0010
#define MIX_PROGRAM_BYTES 0x0420
#define MIX_VECTOR_CPU_MAIL 0x000e
#define MIX_PORT_gShared 0x0100
```

## Tracing

`gc-dsptrace` runs a program in Dolphin's DSP interpreter, and prints each instruction with the registers
and data memory that it changes:

```sh
gc-dsptrace mix.elf -mail 80001000,0 -memory ram.bin -function Mix
```

```text
0025  _start+15                 ilrri $AC0.M, @$AR0                      AR0=084a ACC0=0000630000
0026  _start+16                 srri @$AR1, $AC0.M                       AR1=0002 [0001]=0063
```

`-mail` gives the mails that the CPU sends, `-memory` the contents of main memory, and `-rom` and
`-coefficients` the DSP's ROMs. Dolphin has free replacements for them, `Data/Sys/GC/dsp_rom.bin` and
`dsp_coef.bin`. Raw binaries work too, without names. The tracer is only built if the source of
gc-dspassembler is there, as for the tests.

## From a program to C

`tools/ds2c.py` turns what gc-dspassembler's `gc-dspdis` writes into C that compiles to the
same program:

```sh
gc-dspdis -x program.bin -o program.ds
tools/ds2c.py program.ds -o program.c
gc-dspcc program.c -o copy.bin
```

It finds functions, tables and vectors, and names them by their addresses. From there, give things
names and structure, and compare the program after every step. `--mnemonics` uses the names of the
manual. Conditional calls and returns become jumps, and LLVM may put the blocks of compiled programs in
another order, so those do the same but are not equal.

## Interrupts and ports

```cpp
[[dsp::port("CMBH")]] extern volatile uint16_t gCpuMailHigh;
[[dsp::port(0x0100)]] extern volatile uint16_t gShared[16];

[[dsp::interrupt("cpu_mail")]] void OnMail() { /* ... */ }
```

- `dsp::port` puts a variable at a word address, for hardware registers and for memory that is shared
  with the CPU. The variable has to be `volatile`, and can be an array or a structure. Hardware
  registers also go by their names in the DSP manual.
- `dsp::interrupt` makes a function the handler of an interrupt from 1 to 7: `stack_overflow` (1),
  `accelerator_read_end` (3), `accelerator_write_end` (4), `accelerator_sample_end` (5) and
  `cpu_mail` (7). The handler keeps the registers of what it interrupts, and is enabled before `main`
  runs.

In C before C23, write `__attribute__((dsp_port("CMBH")))` and `__attribute__((dsp_interrupt(7)))`.

## Full control

These are for programs that need particular instructions, such as rewrites of existing ones.

- `dsp::reg("AC1.M")` makes a `volatile` variable stand for a register. Copies between registers,
  ports and constants become single instructions. Other code does not keep these registers.
  Variables of functions can stand for registers and ports too, without `volatile`, to give them names
  that say what they hold:

  ```c
  uint16_t speed DSP_REG("AC1.M") = gParameters.speed; /* C */
  uint16_t speed [[dsp::reg("AC1.M")]] = gParameters.speed; // C++
  ```

- `dsp::instruction(0x8f00)` makes calls of a function a single instruction word.
- `dsp::rom(0x8000)` declares a function that is at an address, such as in the ROM.
- `dsp::code(0)` puts a constant array at an address of the program, such as over the vectors.
  Without an address, `dsp::code` puts it between the functions, in the order of the source. Both can
  have functions in them, for `op::Ilrr` and `op::Callr`.
- `__asm__ volatile("")` is no instruction, but keeps code from being moved over it or joined, and
  `[[gnu::used, gnu::retain]]` keeps functions that nothing uses.
- `[[clang::musttail]] return Next();` ends a function with a jump to another one, or with nothing at
  all if that comes next. Functions can go around in circles this way, if they have no variables in
  memory.
- `dsp::entry` starts the program with a function in place of `main`, without any setup.
- `Dsp/Instructions.hpp` has a function for every instruction, tests of `$SR` for `if`, and hardware
  loops. It is made of `dsp::word`, `dsp::condition`, `dsp::loop` and `dsp::end_loop`.

```cpp
op::BeginLoop(op::AX0L);
op::Mulac(op::AX0, op::ACC0, op::L(op::AX0L, op::AR0)); // with a parallel load
op::Srri(op::AR1, op::AC0M);
op::EndLoop();
op::Cmp();
if (flags::Less()) {
  op::Neg(op::ACC0);
}
```

Functions are in the program in the order of the files that are linked, and then of the source, after
the entry function. Use `-O1` or
higher, because `-O0` copies every value through memory.

## SDK

Programs are compiled with `sdk/include` and linked with `libdsp.a`, which is built from `sdk/src`.
They only get the parts that they use, and `-nostdlib` leaves the library out.

Each part has a header for C and one for C++ beside it: `Dsp/Ports.h` and `Dsp/Ports.hpp`.

| Part                 | Has                                                          |
| -------------------- | ------------------------------------------------------------ |
| `Dsp/Ports`          | Hardware registers by the names of the manual, as `gDSMAH`   |
| `Dsp/Names`          | The same by readable names, as `gDmaMainMemoryHigh`          |
| `Dsp/Interrupts`     | Names of interrupts                                          |
| `Dsp/Mail`           | Mail to and from the CPU                                     |
| `Dsp/Dma`            | Transfers between main memory and the DSP                    |
| `Dsp/Program`        | Giving the DSP to another program                            |
| `Dsp/Registers`      | The DSP's own registers, for full control                    |
| `Dsp/Rom`            | Functions in the ROM                                         |
| `Dsp/Instructions`   | Every instruction and mode by its mnemonic, as `DspLrri`     |
| `Dsp/Operations`     | The same by readable names, as `DspLoadIncrement`            |
| `dsp.h`, `Dsp/Dsp.hpp` | All of these, for C and for C++                            |
| `string.h`           | `memcpy`, `memmove` and `memset`, for even numbers of bytes  |

The SDK is written in C, where instructions are macros, such as `DspClr(DSP_ACC0)`, which is also
`DspClear(DSP_ACC0)`. The C++ headers are inline functions over it, such as `dsp::op::Clr(op::ACC0)`, so both give the same code. Ports and
registers are the same variables in both.

`Dsp/Version.h` has the version of the SDK's interface, `DSP_SDK_VERSION`. The C++ headers state the one
that they were made for, and do not compile if they differ.

## Limits

- `int` has 16 bits and `long` has 32. Larger integers and floating point are not supported.
- Memory is addressed in words, so there is no access to single bytes, and arrays of `char` do not
  work. Pointers converted to integers are byte addresses, twice the word address.
- There is no recursion. Pointers to functions only work in tables in program memory.
- Programs and data have to fit in 4096 words each.

## Credits

- [LLVM and Clang](https://llvm.org), by the LLVM project and its contributors, read the source,
  optimize it, and read the command line.
- **Duddie** and **Tratax** reverse engineered the DSP, and Duddie wrote the *GameCube DSP User's
  Manual*, which the [Dolphin Emulator Project](https://dolphin-emu.org) and its contributors
  [keep and extend](https://github.com/dolphin-emu/dolphin/tree/master/docs/DSP). It names and
  describes the instructions in the SDK. The tracer and the tests run programs in Dolphin's DSP
  interpreter.
- [Metaforce](https://github.com/AxioDL/metaforce), by AxioDL, is where the code style and
  `.clang-format` come from.

## License

GPL-2.0-or-later. See [LICENSE](LICENSE).
