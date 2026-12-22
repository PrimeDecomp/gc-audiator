#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Compiles every instruction of the SDK, in C++ and C, and compares it with what gc-dspassembler makes
# of its name and operands: instructions.py COMPILER ASSEMBLER HEADERS FOLDER

import itertools
import pathlib
import re
import subprocess
import sys

compiler, assembler, headers, folder = sys.argv[1:]
folder = pathlib.Path(folder)
AR = ["AR0", "AR1", "AR2", "AR3"]
IX = ["IX0", "IX1", "IX2", "IX3"]
AX = ["AX0L", "AX1L", "AX0H", "AX1H"]
AXH = ["AX0H", "AX1H"]
ACLM = ["AC0L", "AC1L", "AC0M", "AC1M"]
ALL = AR + IX + ["WR2", "ST1", "AC1H", "CR", "SR", "PRODL", "PRODM2"] + AX + ACLM
ACC = ["ACC0", "ACC1"]
MIDDLE = {"ACC0": "$AC0.M", "ACC1": "$AC1.M"}
LOW = {"ACC0": "$AC0.L", "ACC1": "$AC1.L"}


def text(value):
    if isinstance(value, int):
        return f"#{value & 0xff if value < 0 else value}"
    return "$" + re.sub(r"^(AX\d|AC\d|PROD)(?=[HLM])", r"\1.", value)


def at(value):
    return "@" + text(value)


def short(value):  # as the assembler reads sign-extended bytes
    return f"#{value & 0xffff}"


def other(value):
    return {"ACC0": "ACC1", "ACC1": "ACC0"}[value]


def half(value):  # the low or high part of an accumulator, by operand name
    return MIDDLE[value]


# name: operand lists, then a function that makes the operands of the assembler
P = {}  # parallel
P["Dr"] = P["Ir"] = P["Nr"] = ([AR], lambda a: text(a))
P["Mv"] = ([AX, ACLM], lambda a, b: f"{text(a)}, {text(b)}")
P["S"] = P["Sn"] = ([AR, ACLM], lambda a, b: f"{at(a)}, {text(b)}")
P["L"] = P["Ln"] = ([AX + ACLM, AR], lambda a, b: f"{text(a)}, {at(b)}")
P["Ls"] = P["Lsn"] = P["Lsm"] = P["Lsnm"] = ([AX, ACC], lambda a, b: f"{text(a)}, {MIDDLE[b]}")
P["Sl"] = P["Sln"] = P["Slm"] = P["Slnm"] = ([ACC, AX], lambda a, b: f"{MIDDLE[a]}, {text(b)}")
P["Ld"] = P["Ldn"] = P["Ldm"] = P["Ldnm"] = (
    [["AX0L", "AX0H"], ["AX1L", "AX1H"], AR[:3]], lambda a, b, c: f"{text(a)}, {text(b)}, {at(c)}")
P["Ldax"] = P["Ldaxn"] = P["Ldaxm"] = P["Ldaxnm"] = (
    [["AX0", "AX1"], AR[:2]], lambda a, b: f"{text(a)}, {at(b)}")

I = {}
I["Dar"] = I["Iar"] = I["Subarn"] = ([AR], text)
I["Addarn"] = ([AR, IX], lambda a, b: f"{text(a)}, {text(b)}")
I["Loop"] = ([ALL], text)
I["Loopi"] = ([[1, 200]], text)
for step in ["", "d", "i", "n"]:
    I["Lrr" + step] = ([ALL, AR], lambda a, b: f"{text(a)}, {at(b)}")
    I["Srr" + step] = ([AR, ALL], lambda a, b: f"{at(a)}, {text(b)}")
    I["Ilrr" + step] = ([ACC, AR], lambda a, b: f"{MIDDLE[a]}, {at(b)}")
for name in ["Addi", "Xori", "Andi", "Ori", "Cmpi", "Andf", "Andcf"]:
    I[name] = ([ACC, [0x1234, 0xfedc]], lambda a, b: f"{MIDDLE[a]}, #{b}")
I["Addis"] = I["Cmpis"] = ([ACC, [5, 0x7f]], lambda a, b: f"{MIDDLE[a]}, #{b}")
I["Lris"] = ([AX + ACLM, [5, 0x7f]], lambda a, b: f"{text(a)}, #{b}")
I["Lsl"] = I["Asl"] = ([ACC, [1, 24]], lambda a, b: f"{text(a)}, #{b}")
I["Lsr"] = I["Asr"] = ([ACC, [1, 24]], lambda a, b: f"{text(a)}, #-{b}")
I["Lsrn"] = I["Asrn"] = I["Cmp"] = I["Clrp"] = I["Nx"] = I["Mulaxh"] = I["Tstprod"] = ([], lambda: "")
for name in ["Lsl16", "Lsr16", "Asr16", "Addp", "Subp", "Movp", "Movnp", "Movpz", "Inc", "Dec", "Neg",
             "Clr", "Abs", "Tst"]:
    I[name] = ([ACC], text)
for name in ["Incm", "Decm", "Not"]:
    I[name] = ([ACC], lambda a: MIDDLE[a])
I["Clrl"] = ([ACC], lambda a: LOW[a])
I["Lsrnrx"] = I["Asrnrx"] = ([ACC, AXH], lambda a, b: f"{text(a)}, {text(b)}")
I["Lsrnr"] = I["Asrnr"] = ([ACC], lambda a: f"{text(a)}, {MIDDLE[other(a)]}")
for name in ["Xorr", "Andr", "Orr"]:
    I[name] = ([ACC, AXH], lambda a, b: f"{MIDDLE[a]}, {text(b)}")
for name in ["Andc", "Orc", "Xorc"]:
    I[name] = ([ACC], lambda a: f"{MIDDLE[a]}, {MIDDLE[other(a)]}")
for name in ["Add", "Sub", "Mov"]:
    I[name + "r"] = ([ACC, AX], lambda a, b: f"{text(a)}, {text(b)}")
    I[name + "ax"] = ([ACC, ["AX0", "AX1"]], lambda a, b: f"{text(a)}, {text(b)}")
    I[name] = ([ACC], lambda a: f"{text(a)}, {text(other(a))}")
I["Addaxl"] = ([ACC, ["AX0", "AX1"]], lambda a, b: f"{text(a)}, ${b}.L")
I["Addpaxz"] = ([ACC, ["AX0", "AX1"]], lambda a, b: f"{text(a)}, {text(b)}")
I["Tstaxh"] = ([AXH], text)
I["Cmpaxh"] = ([ACC, AXH], lambda a, b: f"{text(a)}, {text(b)}")
for suffix in ["", "mvz", "ac", "mv"]:
    extra = [ACC] if suffix else []
    I["Mul" + suffix] = ([["AX0", "AX1"]] + extra,
                         lambda a, *c: ", ".join([f"${a}.L", f"${a}.H"] + [text(x) for x in c]))
    I["Mulx" + suffix] = ([["AX0L", "AX0H"], ["AX1L", "AX1H"]] + extra,
                          lambda *c: ", ".join(text(x) for x in c))
    I["Mulc" + suffix] = ([ACC, AXH] + extra,
                          lambda a, *c: ", ".join([MIDDLE[a]] + [text(x) for x in c]))
I["Maddx"] = I["Msubx"] = ([["AX0L", "AX0H"], ["AX1L", "AX1H"]], lambda a, b: f"{text(a)}, {text(b)}")
I["Maddc"] = I["Msubc"] = ([ACC, ["AX1L", "AX1H"]], lambda a, b: f"{MIDDLE[a]}, {text(b)}")
I["Madd"] = I["Msub"] = ([["AX0", "AX1"]], lambda a: f"${a}.L, ${a}.H")

I["Jmpr"] = I["Callr"] = ([AR], text)

CONDITIONS = {"GREATER_EQUAL": "GE", "LESS": "L", "GREATER": "G", "LESS_EQUAL": "LE", "NOT_ZERO": "NZ",
              "ZERO": "Z", "NOT_CARRY": "NC", "CARRY": "C", "NOT_LOGIC_ZERO": "LNZ",
              "LOGIC_ZERO": "LZ", "OVERFLOW": "O"}
I["Ifcc"] = ([list(CONDITIONS)], lambda a: "IF" + CONDITIONS[a])
I["Sbclr"] = I["Sbset"] = ([[0, 3, 7]], lambda a: f"#{a}")
for name in ["Set16", "Set40", "M0", "M2", "Clr15", "Set15"]:
    I[name] = ([], lambda: "")
MODES = {"Sbclr", "Sbset", "Set16", "Set40", "M0", "M2", "Clr15", "Set15"}  # not in dsp::op


def read(name):
    return pathlib.Path(headers, name).read_text()


# Every instruction has to be in both languages, by its mnemonic and by a readable name.
others = {"Word", "Word2", "WordAddress"}
tested = I.keys() | P.keys() | {"BeginLoop", "BeginLoopi", "EndLoop", "LriAddress", "Rti"}
in_cpp = set(re.findall(r"DSP_(?:OP void|EXT) (\w+)\(", read("Instructions.hpp")))
in_c = set(re.findall(r"^#define Dsp(\w+)\(", read("Instructions.h"), flags=re.M))
in_c |= set(re.findall(r"^void Dsp(\w+)\(", read("Instructions.h"), flags=re.M)) - {"BeginLoopWord"}
if in_cpp - {"Nop", "Halt"} - others != tested or in_c - {"Nop", "Halt"} - others != tested:
    sys.exit(f"not in both languages, or not tested: {sorted((in_cpp ^ in_c) | (in_c ^ tested))}")

names = {mnemonic: name for name, mnemonic in
         re.findall(r"^#define Dsp(\w+) Dsp(\w+)$", read("Operations.h"), flags=re.M)}
cpp_names = {mnemonic: name for name, mnemonic in
             re.findall(r"DSP_(?:OP void|EXT) (\w+)\([^)]*\) \{\s*(?:return )?(?:op::)?(\w+)\((?:\w+(?:, \w+)*)?\);\s*\}",
                        read("Operations.hpp")) if mnemonic not in {"Sbclr", "Sbset"}}
if names != cpp_names or names.keys() != tested - {"BeginLoop", "EndLoop", "Sbclr", "Sbset"}:
    sys.exit(f"readable names differ: {sorted(set(names.items()) ^ set(cpp_names.items()))}")

cpp, c, lines = [], [], []


def argument(value, language):
    if isinstance(value, int):
        return str(value)
    return ("op::" if language == "cpp" else "DSP_") + value


def call(name, values, language):
    joined = ", ".join(argument(value, language) for value in values)
    if language == "cpp" and name in MODES:
        return f"{name}({joined})"
    return f"op::{name}({joined})" if language == "cpp" else f"Dsp{name}({joined})"


for name, (operands, form) in I.items():
    for values in itertools.product(*operands):
        cpp.append(call(name, values, "cpp"))
        c.append(call(name, values, "c"))
        lines.append(form(*values) if name == "Ifcc" else f"{name.upper()} {form(*values)}")
for name, (operands, form) in P.items():
    for values in itertools.product(*operands):
        cpp.append(f"op::Add(op::ACC0, {call(name, values, 'cpp')})")
        c.append(f"DspAdd(DSP_ACC0, {call(name, values, 'c')})")
        lines.append(f"ADD'{name.upper()} $ACC0, $ACC1 : {form(*values)}")

# Loops, whose last instruction has one word or two.
for i, (count, begin) in enumerate([("$AX1.L", "BeginLoop({}AX1L)"), ("#7", "BeginLoopi(7)")]):
    name = "BLOOP" if i == 0 else "BLOOPI"
    for last in [("Srri", ("AR1", "AC0M")), ("Addi", ("ACC0", 1234))]:
        body = [("Clr", ("ACC1",)), last]
        for language, out in [("cpp", cpp), ("c", c)]:
            prefix, constant = ("op::", "op::") if language == "cpp" else ("Dsp", "DSP_")
            out += ([prefix + begin.format(constant)] + [call(*step, language) for step in body] +
                    [prefix + "EndLoop()"])
        label = f"last{i}{last[0]}"
        lines += [f"{name} {count}, {label}"]
        lines += [f"{step} {I[step][1](*values)}" for step, values in body[:1]]
        lines += [f"{label}: {last[0]} {I[last[0]][1](*last[1])}"]

# A branch on flags. LLVM must not move what both sides begin with to before it.
sides = [("Lrri", ("AX0L", "AR0")), ("Clr", ("ACC0",))], [("Lrri", ("AX0L", "AR0")), ("Clr", ("ACC1",))]
for language, out in [("cpp", cpp), ("c", c)]:
    compare = "op::Cmp()" if language == "cpp" else "DspCmp()"
    test = "flags::Zero()" if language == "cpp" else "DspIsZero()"
    register = "rAR0 = 5"
    first, second = ("; ".join([register] + [call(*step, language) for step in side]) for side in sides)
    out += [compare, f"if ({test}) {{ {first}; }} else {{ {second}; }}"]
first, second = ("\n".join(["LRI $AR0, #5"] + [f"{step.upper()} {I[step][1](*values)}"
                                               for step, values in side]) for side in sides)
lines += ["CMP", "JNZ other", first, "JMP both", "other: " + second, "both:"]

cpp, c = ";\n".join(cpp), ";\n".join(c)


# The same program with the readable names.
def rename(text, prefix):
    return re.sub(rf"\b{prefix}(\w+)(?=\()", lambda m: prefix + names.get(m[1], m[1]), text)


readable = re.sub(r"(?<![:\w])(\w+)(?=\()", lambda m: names.get(m[1], m[1]), rename(cpp, "op::"))
for file, text in [("All", cpp), ("AllReadable", readable)]:
    (folder / f"{file}.cpp").write_text("#include <Dsp/Dsp.hpp>\nusing namespace dsp;\n"
                                        "[[dsp::entry]] void Start() {\n" + text + ";\n}\n")
for file, text in [("All", c), ("AllReadable", rename(c, "Dsp"))]:
    (folder / f"{file}.c").write_text(
        "#include <dsp.h>\n__attribute__((dsp_entry)) void Start(void) {\n" + text + ";\n}\n")
(folder / "All.ds").write_text("RTI\nNOP\n" * 8 + "\n".join(lines) + "\nHALT\n")
subprocess.run([assembler, folder / "All.ds", "-o", folder / "AllExpected.bin"], check=True)
expected = (folder / "AllExpected.bin").read_bytes()
for file in ["All.cpp", "All.c", "AllReadable.cpp", "AllReadable.c"]:
    subprocess.run([compiler, "cc", folder / file, "-o", folder / "All.bin"], check=True)
    actual = (folder / "All.bin").read_bytes()
    size = len(actual.rstrip(b"\0"))
    if actual[:len(expected)] != expected or size > len(expected):
        first = next((i for i, (a, b) in enumerate(zip(actual, expected)) if a != b), 0) // 2
        sys.exit(f"{file}: different at 0x{first:x}")
print(f"{len(lines)} instructions")
