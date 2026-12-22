#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compiles random programs for the DSP and for this computer, and compares what they compute.

fuzz.py BUILD_FOLDER [ROUNDS] [SEED]
"""
import concurrent.futures
import os
import pathlib
import random
import subprocess
import sys
import tempfile

TYPES = ["int16_t", "uint16_t", "int32_t", "uint32_t"]
TESTS = pathlib.Path(__file__).resolve().parent
COMPILER = os.environ.get("CXX", "c++")


class Program:
    """Every operation is done in a type of known size, and none has undefined results."""

    def __init__(self, seed):
        self.random = random.Random(seed)
        self.names = []

    def value(self, depth):
        r = self.random
        if depth == 0 or r.random() < 0.2:
            if self.names and r.random() < 0.75:
                return r.choice(self.names)
            return f"uint32_t({r.choice([0, 1, 2, 3, 0x7fff, 0x8000, 0xffff, 0x10000, 0x7fffffff, 0x80000000, 0xffffffff, r.getrandbits(32), r.getrandbits(16)])}u)"
        kind = r.randrange(9)
        wide = r.choice(["int32_t", "uint32_t"])
        small = r.choice(TYPES)
        a = self.value(depth - 1)
        b = self.value(depth - 1)
        if kind <= 1:
            return f"uint32_t(uint32_t({a}) {r.choice('+-*')} uint32_t({b}))"
        if kind == 2:
            return f"({wide}({a}) {r.choice('&|^')} {wide}({b}))"
        if kind == 3:
            return f"(uint32_t({a}) {r.choice(['<<', '>>'])} (uint32_t({b}) & 31u))"
        if kind == 4:
            return f"(int32_t({a}) >> (uint32_t({b}) & 31u))"
        if kind == 5:
            return f"{small}({a})"
        if kind == 6:
            t = r.choice(TYPES)
            return f"uint32_t({t}({a}) {r.choice(['<', '>', '<=', '>=', '==', '!='])} {t}({b}))"
        if kind == 7:
            return f"(uint16_t({a}) & 1u ? uint32_t({b}) : uint32_t({self.value(depth - 1)}))"
        t = r.choice(["uint32_t", "uint16_t"])
        return f"uint32_t({t}({a}) {r.choice('/%')} {t}({t}({b}) | 1u))"

    def block(self, depth, indent):
        r = self.random
        lines = []
        for _ in range(r.randint(1, 4)):
            kind = r.randrange(6)
            if kind <= 1 or depth == 0:
                lines.append(f"{r.choice(self.variables)} = {r.choice(TYPES)}({self.value(2)});")
            elif kind == 2:
                lines.append(f"gArray[uint16_t({self.value(1)}) & 7] = {self.value(2)};")
            elif kind == 3:
                lines.append(f"if ({self.value(2)}) {{")
                lines += self.block(depth - 1, indent + 1)
                lines.append("} else {")
                lines += self.block(depth - 1, indent + 1)
                lines.append("}")
            elif kind == 4:
                name = f"i{indent}"
                lines.append(f"for (uint16_t {name} = 0; {name} < {r.randint(1, 5)}; ++{name}) {{")
                self.names.append(name)
                lines += self.block(depth - 1, indent + 1)
                self.names.remove(name)
                lines.append("}")
            else:
                lines.append(f"switch (uint16_t({self.value(1)}) & 3) {{")
                for case in range(3):
                    lines.append(f"case {case}: {{")
                    lines += self.block(depth - 1, indent + 1)
                    lines.append("}" if r.random() < 0.3 else "} break;")
                lines.append("}")
        return ["  " + line for line in lines]

    def source(self):
        r = self.random
        lines = ['#include "Result.hpp"', ""]
        values = ", ".join(str(r.getrandbits(32)) + "u" for _ in range(8))
        lines += [f"static uint32_t gArray[8] = {{{values}}};", ""]
        for f in range(2):
            self.variables = [f"v{i}" for i in range(4)]
            types = [r.choice(TYPES) for _ in range(6)]
            lines.append(f"static NOINLINE {types[4]} F{f}({types[0]} a, {types[1]} b) {{")
            self.names = ["a", "b"]
            for name in self.variables:
                lines.append(f"  {r.choice(TYPES)} {name} = {r.choice(TYPES)}({self.value(2)});")
                self.names.append(name)
            self.names.append(f"gArray[uint16_t(a) & 7]")
            lines += self.block(2, 0)
            lines += [f"  return {types[4]}({self.value(2)});", "}", ""]
        lines.append("void Test() {")
        for _ in range(4):
            f = r.randrange(2)
            arguments = [f"uint32_t({r.getrandbits(32)}u)", f"gArray[{r.randrange(8)}]"]
            lines.append(f"  Result(uint32_t(F{f}({arguments[0]}, {arguments[1]})));")
        lines += ["  for (uint32_t value : gArray) {", "    Result(value);", "  }", "}", ""]
        return "\n".join(lines)


def check(build, folder, seed):
    source = folder / f"{seed}.cpp"
    source.write_text(Program(seed).source())
    native = folder / f"{seed}.native"
    subprocess.run([COMPILER, "-w", "-O0", f"-I{TESTS}", source, "-o", native], check=True)
    expected = subprocess.run([native], check=True, capture_output=True, text=True).stdout
    outcomes = []
    for level in "0123sz":
        program = folder / f"{seed}.{level}.bin"
        compiler = subprocess.run([build / "gc-audiator", "cc", f"-O{level}", f"-I{TESTS}", source,
                                   "-o", program], capture_output=True, text=True)
        if compiler.returncode != 0:
            outcomes.append((level, compiler.stderr.strip().splitlines()[-1][:160]))
            continue
        actual = subprocess.run([build / "RunProgram", program, "0xc00", "0x200"],
                                capture_output=True, text=True)
        outcomes.append((level, "ok" if actual.stdout == expected else "DIFFERENT"))
    return seed, outcomes


def main():
    build = pathlib.Path(sys.argv[1]).resolve()
    rounds = int(sys.argv[2]) if len(sys.argv) > 2 else 100
    seed = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    counts = {}
    failed = False
    with tempfile.TemporaryDirectory() as folder, concurrent.futures.ThreadPoolExecutor() as pool:
        jobs = [pool.submit(check, build, pathlib.Path(folder), seed + i) for i in range(rounds)]
        for job in jobs:
            seed, outcomes = job.result()
            for level, outcome in outcomes:
                kind = "too big" if "words, but only" in outcome or "fit in data" in outcome else outcome
                counts[kind if kind in ("ok", "too big", "DIFFERENT") else "rejected"] = \
                    counts.get(kind if kind in ("ok", "too big", "DIFFERENT") else "rejected", 0) + 1
                if kind not in ("ok", "too big"):
                    failed = True
                    print(f"seed {seed} -O{level}: {outcome}")
    print(counts)
    return failed


if __name__ == "__main__":
    sys.exit(main())
