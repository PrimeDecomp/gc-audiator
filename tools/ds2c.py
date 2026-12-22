#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Turns the disassembly of a DSP program into C for gc-dspcc.

    gc-dspdis -x program.bin -o program.ds
    ds2c.py program.ds -o program.c
    gc-dspcc program.c -o copy.bin      (the same as program.bin)

The result is a start for a readable version, not one itself: every function, table and label has a
name with its address, data memory is one array, and most lines are an instruction. It compiles to the
same program, so that every step from there can be checked by comparing the two.

It finds functions by following calls, jumps, tables and vectors. Code that ds2c.py takes for data, or
the other way around, is a matter of what gc-dspdis wrote: see its option --entry.

Two things keep a program from being the same, though it does the same: gc-dspcc writes conditional
calls and returns as jumps, and LLVM may move the blocks of what a compiler wrote. A table with both
addresses of functions and other numbers keeps all of them as numbers.
"""

import argparse
import dataclasses
import pathlib
import re
import sys

SDK = pathlib.Path(__file__).resolve().parent.parent / "sdk" / "include" / "Dsp"

FIRST_CODE = 0x10  # after the vectors

CONDITIONS = {
    "ge": "GreaterEqual", "l": "Less", "g": "Greater", "le": "LessEqual", "nz": "NotZero",
    "z": "Zero", "nc": "NotCarry", "c": "Carry", "x8": "NotX8", "x9": "X8", "xa": "NotXA",
    "xb": "XA", "lnz": "NotLogicZero", "lz": "LogicZero", "o": "Overflow",
}
CONDITION_ORDER = list(CONDITIONS)

HEADER = """#include <dsp.h>

/* Ends with a jump to another function. */
#define TAIL __attribute__((musttail)) return
#define FUNCTION __attribute__((noinline)) void
/* For functions that nothing uses. */
#define KEPT __attribute__((used, retain))
#define ENTRY __attribute__((dsp_entry))
#define TABLE __attribute__((dsp_code)) const
/* Keeps the compiler from copying what follows, and from turning a branch over a jump into one. */
#define KEEP() __asm__ volatile("")

typedef void (*Function)(void);

extern volatile uint16_t gData[DSP_DATA_WORDS] DSP_PORT(0);
"""


class ConversionError(Exception):
    pass


@dataclasses.dataclass
class Line:
    address: int
    name: str
    operands: str
    words: list

    @property
    def parts(self):
        return [part.strip() for part in self.operands.split(",")] if self.operands else []

    @property
    def condition(self):
        """That of a conditional jump, call or return, with what it is."""
        word = self.words[0]
        for base, kind in [(0x0290, "jump"), (0x02B0, "call"), (0x02D0, "return")]:
            if word & 0xFFF0 == base and word & 15 < 15:
                return kind, CONDITIONS[CONDITION_ORDER[word & 15]]
        return None

    @property
    def is_jump(self):
        return self.words[0] == 0x029F

    @property
    def is_call(self):
        return self.words[0] == 0x02BF

    @property
    def is_data(self):
        return self.name == "cw"

    @property
    def target(self):
        """Where a jump or call goes, or the last instruction of a loop."""
        word = self.words[0]
        has_target = (word & 0xFFF0 in (0x0290, 0x02B0) or word & 0xFFE0 == 0x0060
                      or word & 0xFF00 == 0x1100)
        return self.words[1] if has_target and len(self.words) == 2 else None

    @property
    def ends(self):
        """If the next line is only reached by a jump."""
        return self.words[0] in (0x029F, 0x02DF, 0x02FF, 0x0021)


def read_listing(text):
    lines, labels, waiting = [], {}, []
    for number, row in enumerate(text.splitlines(), 1):
        row = row.rstrip()
        if match := re.fullmatch(r"(\w+):", row):
            waiting.append(match[1])
        elif match := re.fullmatch(r"\s+(\S+)\s*(.*?)\s*; ([0-9a-f]{4}): ([0-9a-f ]+)", row):
            address = int(match[3], 16)
            labels.update((label, address) for label in waiting)
            waiting = []
            words = [int(word, 16) for word in match[4].split()]
            lines.append(Line(address, match[1].lower(), match[2], words))
        elif row and not row.lstrip().startswith(";"):
            raise ConversionError(f"line {number} has no address: use gc-dspdis -x")

    if not lines:
        raise ConversionError("there is no code")

    return lines, labels


def drop_padding(lines):
    while lines[-1].name == "nop":
        lines.pop()


class Names:
    """What the SDK calls things."""

    def __init__(self, folder, mnemonics):
        operations = (folder / "Operations.h").read_text()
        names = re.findall(r"^#define Dsp(\w+) Dsp(\w+)$", operations, flags=re.M)
        self.operations = {} if mnemonics else {mnemonic: name for name, mnemonic in names}

        ports = (folder / ("Ports.h" if mnemonics else "Names.h")).read_text()
        self.ports = {port: name for name, port in
                      re.findall(r"(g\w+) DSP_PORT\(\"(\w+)\"\)", ports)}

        rom = (folder / "Rom.h").read_text()
        functions = re.findall(
            r"void (\w+)\(void\) __attribute__\(\((\w+)\((0x\w+)\)(, noreturn)?", rom)
        self.rom = {int(address, 16): name for name, kind, address, _ in functions}
        self.loaders = {int(address, 16) for _, kind, address, _ in functions if kind == "dsp_loader"}
        self.ends = {int(address, 16) for *_, address, ends in functions if ends}

        self.status = {}
        if not mnemonics:
            for name, kind, bit in re.findall(r"#define Dsp(\w+)\(\) Dsp(Sb\w+)\((\d)\)", operations):
                self.status[kind, int(bit)] = name

    def call(self, mnemonic, *operands):
        return f"Dsp{self.operations.get(mnemonic, mnemonic)}({', '.join(operands)})"


def register(text):
    return text.strip().lstrip("@$").replace(".", "")


def constant(text):
    return "DSP_" + register(text)


def variable(text):
    return "r" + register(text)


def accumulator(text):
    return "DSP_ACC" + re.search(r"AC+(\d)", text)[1]


def pair(text):
    return "DSP_AX" + re.search(r"AX(\d)", text)[1]


def signed_byte(word):
    value = word & 0xFF
    return str(value - 256 if value > 127 else value)


# How the operands of an instruction become parameters: r a register, a an accumulator, p a pair of
# $AX0 or $AX1, i a constant, and - one that the SDK leaves out because it is fixed.
OPERANDS = {
    "r": "dar iar subarn loop jmpr callr tstaxh",
    "rr": "addarn lrr lrrd lrri lrrn srr srrd srri srrn mulx maddx msubx",
    "ar": "ilrr ilrrd ilrri ilrrn xorr andr orr addr subr movr lsrnrx asrnrx cmpaxh mulc maddc msubc",
    "ai": "addi xori andi ori cmpi andf andcf",
    "a": "lsl16 lsr16 asr16 addp subp movp movnp movpz inc dec neg clr abs tst incm decm not clrl add "
         "sub mov andc orc xorc lsrnr asrnr",
    "ap": "addax subax movax addaxl addpaxz",
    "p": "mul madd msub",
    "p-a": "mulmv mulmvz mulac",
    "rra": "mulxmv mulxmvz mulxac",
    "ara": "mulcmv mulcmvz mulcac",
    "": "lsrn asrn clrp nx mulaxh tstprod cmp set16 set40 m0 m2 clr15 set15 halt nop rti",
}
OPERANDS = {name: form for form, names in OPERANDS.items() for name in names.split()}

PARALLEL = {
    "r": "dr ir nr",
    "rr": "mv l ln s sn",
    "ra": "ls lsn lsm lsnm",
    "ar": "sl sln slm slnm",
    "rrr": "ld ldn ldm ldnm",
    "pr": "ldax ldaxn ldaxm ldaxnm",
}
PARALLEL = {name: form for form, names in PARALLEL.items() for name in names.split()}

FORMS = {"r": constant, "a": accumulator, "p": pair, "i": lambda text: text.lstrip("#")}


def fill(form, parts):
    return [FORMS[kind](part) for kind, part in zip(form, parts) if kind != "-"]


class Converter:
    def __init__(self, listing, names, entry):
        self.names = names
        self.entry = entry
        self.lines, self.labels = read_listing(listing)
        drop_padding(self.lines)
        self.places = {line.address: i for i, line in enumerate(self.lines)}
        self.vectors = [line for line in self.lines if line.address < FIRST_CODE]
        self.code = [line for line in self.lines if line.address >= FIRST_CODE]
        self.end = self.lines[-1].address + len(self.lines[-1].words)
        self.unused = set()
        self.rom = set()

        self.find_tables()
        self.find_functions()
        self.loop_ends = [line.target for line in self.code if line.name in ("bloop", "bloopi")]

    # What is where.

    def is_return_from_loader(self, line):
        """If a loader in the ROM comes back to this line, after setting $AR0 and a jump."""
        place = self.places[line.address]
        before = self.lines[max(place - 2, 0):place]
        return (len(before) == 2 and before[0].words == [0x0080, line.address]
                and before[1].is_jump and before[1].target in self.names.loaders)

    def is_code(self, address):
        return FIRST_CODE <= address < self.end and address in self.places

    def pointer(self, line):
        """What a word of a table points at, if all of them point at functions."""
        return self.pointers.get(line.address)

    def find_tables(self):
        self.tables = {address for name, address in self.labels.items()
                       if address in self.places and self.lines[self.places[address]].is_data}
        last = None
        for line in self.code:
            if line.is_data and not (last and last.is_data):
                self.tables.add(line.address)
            last = line

        self.pointers = {}  # by the address of the word
        self.functions = set()
        self.sort()
        for start in self.starts:
            words = [line for line in self.part(start) if line.is_data]
            if (any(self.is_code(line.words[0]) for line in words)
                    and all(self.is_code(line.words[0]) or line.words[0] in self.names.rom
                            for line in words)):
                self.pointers |= {line.address: line.words[0] for line in words}

    def find_functions(self):
        self.functions = {self.entry}
        last = None
        for line in self.lines:
            if (line.is_call or (line.condition and line.condition[0] == "call")
                    or (line.is_jump and line.address < FIRST_CODE)) and self.is_code(line.target):
                self.functions.add(line.target)
            if line.is_data and self.is_code(self.pointer(line) or 0):
                self.functions.add(self.pointer(line))
            if last and last.is_data and not line.is_data and line.address >= FIRST_CODE:
                self.functions.add(line.address)
            last = line

        self.find_halts()
        self.functions -= self.tables
        self.find_jumps_between_functions()
        self.find_unused_functions()
        self.find_jumps_between_functions()

    def find_halts(self):
        """The compiler writes these itself, where a function ends with a jump to one in the ROM that
        does not return."""
        used = {line.target for line in self.lines}
        self.halts = {line.address for before, line in zip(self.code, self.code[1:])
                      if line.name == "halt" and line.address not in used
                      and before.is_jump and before.target in self.names.ends}
        self.functions |= {halt + 1 for halt in self.halts if self.is_code(halt + 1)}

    def sort(self):
        self.starts = sorted(self.functions | self.tables)

    def home(self, address):
        return max((start for start in self.starts if start <= address), default=None)

    def find_jumps_between_functions(self):
        """What another function jumps to is a function too."""
        while True:
            self.sort()
            found = {line.target for line in self.code
                     if (line.is_jump or line.condition) and line.target is not None
                     and self.is_code(line.target) and self.home(line.address) != self.home(line.target)}
            if found <= self.functions:
                return

            self.functions |= found

    def find_unused_functions(self):
        """Code after an end that is only used by itself, or not at all, like a halt after a jump."""
        users = {}
        for line in self.lines:
            if line.target is not None and line.name not in ("bloop", "bloopi"):
                users.setdefault(line.target, []).append(line.address)

        for line, after in zip(self.code, self.code[1:]):
            start = after.address
            if (line.ends and not line.is_data and not after.is_data
                    and after.name != "nop" and start not in self.functions | self.halts
                    and not self.is_return_from_loader(after)
                    and all(user >= start for user in users.get(start, []))
                    and (line.words[0] == 0x02DF or start not in users)):
                self.functions.add(start)
                self.unused.add(start)

    # Names.

    def function(self, address):
        if self.is_code(address):
            return f"Function{address:04x}"

        self.rom.add(address)
        return self.names.rom.get(address, f"Rom{address:04x}")

    def table(self, address):
        return f"kTable{address:04x}"

    def has_functions(self, address):
        return any(self.pointer(line) is not None for line in self.part(address))

    def declare_table(self, address):
        kind = "Function" if self.has_functions(address) else "uint16_t"
        return f"TABLE {kind} {self.table(address)}[]"

    def memory(self, text):
        name = text.strip().lstrip("@")
        if match := re.fullmatch(r"COEF_A([12])_(\d)", name):
            return f"gCoefficients[{int(match[2]) * 2 + int(match[1]) - 1}]"
        if not name.startswith("0x"):
            return self.names.ports.get(name, "g" + name)

        address = int(name, 16)
        if address < 0x1000:
            return f"gData[0x{address:04x}]"
        if address < 0x1800:
            return f"gCoefficientRom[0x{address - 0x1000:03x}]"
        raise ConversionError(f"there is no memory at 0x{address:04x}")

    # Instructions.

    def parallel(self, name, operands):
        parts = [part.strip() for part in operands.split(",")]
        return self.names.call(name.capitalize(), *fill(PARALLEL[name], parts))

    def instruction(self, line):
        name, operands, extra = line.name, line.operands, []
        if "'" in name:
            name, extension = name.split("'")
            operands, _, more = operands.partition(":")
            extra = [self.parallel(extension, more)]

        parts = [part.strip() for part in operands.split(",")] if operands.strip() else []
        word = line.words[0]

        def call(*parameters):
            return self.names.call(name.capitalize(), *parameters, *extra) + ";"

        if name == "mrr":
            return f"{variable(parts[0])} = {variable(parts[1])};"
        if name == "lri":
            value = parts[1].lstrip("#")
            if value.startswith("0x"):
                return f"{variable(parts[0])} = {value};"
            if self.labels[value] not in self.tables:
                raise ConversionError(f"0x{line.address:04x} uses the address of code")
            return self.names.call("LriAddress", constant(parts[0]),
                                   self.table(self.labels[value])) + ";"
        if name == "si":
            return f"{self.memory(parts[0])} = {parts[1].lstrip('#')};"
        if name in ("lr", "lrs"):
            return f"{variable(parts[0])} = {self.memory(parts[1])};"
        if name in ("sr", "srs"):
            return f"{self.memory(parts[0])} = {variable(parts[1])};"
        if name in ("sbset", "sbclr"):
            bit = word & 7
            if status := self.names.status.get((name.capitalize(), bit)):
                return f"Dsp{status}();"
            return call(str(bit))
        if name == "loopi":
            return call(parts[0][1:])
        if name == "bloop":
            return f"DspBeginLoop({constant(parts[0])});"
        if name == "bloopi":
            return self.names.call("BeginLoopi", parts[0][1:]) + ";"
        if name in ("addis", "cmpis"):
            return call(accumulator(parts[0]), signed_byte(word))
        if name == "lris":
            return call(constant(parts[0]), signed_byte(word))
        if name in ("lsl", "asl"):
            return call(accumulator(parts[0]), str(word & 63))
        if name in ("lsr", "asr"):
            return call(accumulator(parts[0]), str(64 - (word & 63)))
        if word & 0xFFF0 == 0x0270 and word & 15 < 15:
            condition = re.sub(r"(?<=[a-z])(?=[A-Z])", "_", CONDITIONS[CONDITION_ORDER[word & 15]])
            return self.names.call("Ifcc", "DSP_" + condition.upper()) + ";"
        if name in OPERANDS:
            return call(*fill(OPERANDS[name], parts))

        # Anything else is written as its words.
        if len(line.words) == 2:
            return f"DspWord2(0x{line.words[0]:04x}, 0x{line.words[1]:04x});"
        return f"DspWord(0x{word:04x});"

    # Functions and tables.

    def part(self, start):
        after = [other for other in self.starts if other > start]
        end = after[0] if after else self.end
        return [line for line in self.code if start <= line.address < end]

    def convert_table(self, start):
        words = [self.function(self.pointer(line)) if self.pointer(line) is not None
                 else f"0x{line.words[0]:04x}" for line in self.part(start)]
        return f"{self.declare_table(start)} = {{\n" + "".join(f"    {word},\n" for word in words) + "};\n"

    def go_to(self, address, start, end):
        if start <= address < end:
            return f"goto L{address:04x};"
        tail = "" if address in self.names.ends else "TAIL "
        return f"{tail}{self.function(address)}();"

    def convert_function(self, start):
        lines = self.part(start)
        end = lines[-1].address + len(lines[-1].words)
        targets = {line.target for line in lines
                   if line.is_jump or (line.condition and line.condition[0] == "jump")}
        text, skipped = [], None
        for i, line in enumerate(lines):
            after = lines[i + 1] if i + 1 < len(lines) else None
            if line.address in targets:
                text.append(("\n" if i else "") + f"L{line.address:04x}:\n  KEEP();")
            if line.address == skipped:
                continue

            # Functions of the ROM that come back to $AR0. The compiler sets that.
            if (line.words[0] == 0x0080 and after and after.is_jump
                    and after.target in self.names.loaders
                    and line.words[1] == after.address + 2):
                text.append(f"  {self.function(after.target)}();")
                skipped = after.address
                continue

            if line.is_jump:
                text.append("  " + self.go_to(line.target, start, end))
                if after and after.address in self.halts:
                    skipped = after.address
            elif line.condition:
                kind, condition = line.condition
                body, barrier = "return;", ""
                if kind == "call":
                    body = f"{self.function(line.target)}();"
                elif kind == "jump":
                    body = self.go_to(line.target, start, end)
                    if after and after.is_jump and line.target == after.address + 2 \
                            and after.address not in targets:
                        condition = condition[3:] if condition.startswith("Not") else "Not" + condition
                        condition = {"NotLess": "GreaterEqual", "NotGreaterEqual": "Less",
                                     "NotGreater": "LessEqual", "NotLessEqual": "Greater",
                                     }.get(condition, condition)
                        if condition == "NotOverflow":
                            raise ConversionError(f"0x{line.address:04x} has no opposite")
                        body = self.go_to(after.target, start, end)
                        barrier = "    KEEP();\n"
                        skipped = after.address
                text.append(f"  if (DspIs{condition}()) {{\n{barrier}    {body}\n  }}")
            elif line.is_call:
                text.append(f"  {self.function(line.target)}();")
            elif line.words[0] == 0x02DF:
                if after:
                    text.append("  return;")
            else:
                text.append("  " + self.instruction(line))

            text += ["  DspEndLoop();"] * self.loop_ends.count(line.address)

        if not lines[-1].ends:
            text.append("  " + self.go_to(end, start, end))

        kind = "ENTRY " if start == self.entry else "KEPT " if start in self.unused else ""
        return f"{kind}FUNCTION {self.function(start)}(void) {{\n" + "\n".join(text) + "\n}\n"

    def convert_vectors(self):
        words = {}
        for line in self.vectors:
            for i, word in enumerate(line.words):
                words[line.address + i] = f"{{0x{word:04x}}}"
            if line.is_jump and self.is_code(line.target):
                words[line.address + 1] = f"{{.handler = {self.function(line.target)}}}"

        if len(words) != FIRST_CODE:
            raise ConversionError("the program does not start with vectors")

        rows = [f"    {{{words[i]}, {words[i + 1]}}},\n" for i in range(0, FIRST_CODE, 2)]
        return ("typedef union {\n  uint16_t opcode;\n  Function handler;\n} VectorWord;\n\n"
                "__attribute__((dsp_code(0))) const VectorWord kVectors[DSP_VECTOR_COUNT][2] = {\n"
                + "".join(rows) + "};\n")

    def convert(self):
        parts = [self.convert_table(start) if start in self.tables else self.convert_function(start)
                 for start in self.starts]
        if self.starts[0] != self.code[0].address:
            raise ConversionError(f"nothing uses the code at 0x{self.code[0].address:04x}")

        vectors = self.convert_vectors()
        rom = [f"void {self.function(address)}(void) __attribute__((dsp_rom(0x{address:04x})));\n"
               for address in sorted(self.rom) if address not in self.names.rom]
        functions = [f"void {self.function(address)}(void);\n" for address in sorted(self.functions)]
        tables = [f"extern {self.declare_table(address)};\n" for address in sorted(self.tables)]
        groups = ["".join(group) for group in (rom, functions, tables) if group]
        return "\n".join([HEADER, *groups, vectors, *parts])


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("input", help="what gc-dspdis -x wrote, or - for standard input")
    parser.add_argument("-o", "--output", help="C source to write [standard output]")
    parser.add_argument("-e", "--entry", type=lambda text: int(text, 0), default=FIRST_CODE,
                        help="where the program starts [0x0010]")
    parser.add_argument("-m", "--mnemonics", action="store_true",
                        help="use the names of the manual instead of readable ones")
    parser.add_argument("--sdk", type=pathlib.Path, default=SDK,
                        help="folder with the SDK's headers")
    options = parser.parse_args()

    try:
        text = sys.stdin.read() if options.input == "-" else pathlib.Path(options.input).read_text()
        names = Names(options.sdk, options.mnemonics)
        result = Converter(text, names, options.entry).convert()
    except (ConversionError, OSError) as error:
        sys.exit(f"ds2c.py: {options.input}: {error}")

    if options.output:
        pathlib.Path(options.output).write_text(result)
    else:
        sys.stdout.write(result)


if __name__ == "__main__":
    main()
