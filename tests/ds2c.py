# SPDX-License-Identifier: GPL-2.0-or-later
"""Checks that tools/ds2c.py makes C that compiles to the program it came from."""

import pathlib
import subprocess
import sys

compiler, assembler, disassembler, source, instructions, folder = sys.argv[1:]
source = pathlib.Path(source)
folder = pathlib.Path(folder)
folder.mkdir(parents=True, exist_ok=True)


def run(*command):
    subprocess.run([str(part) for part in command], check=True)


def compile_source(path, output, *options):
    run(compiler, "cc", *options, path, "-o", output)


def words(path):
    """Without the zeros that fill a program up."""
    return path.read_bytes().rstrip(b"\0")


programs = [pathlib.Path(instructions)]
run(assembler, source / "tests/RoundTrip.ds", "-o", folder / "RoundTrip.bin")
programs.append(folder / "RoundTrip.bin")
for name in ["Registers.cpp", "Tables.c"]:
    programs.append(folder / name.replace(".", "_") / "Program.bin")
    programs[-1].parent.mkdir(exist_ok=True)
    compile_source(source / "tests" / name, programs[-1])

failed = False
for program in programs:
    listing, result, copy = (folder / f"Copy{end}" for end in [".ds", ".c", ".bin"])
    run(disassembler, program, "-o", listing)
    for names in [[], ["--mnemonics"]]:
        run(sys.executable, source / "tools/ds2c.py", listing, "-o", result, *names)
        for level in ["-O1", "-O2", "-O3", "-Os", "-Oz"]:
            compile_source(result, copy, level)
            if words(copy) != words(program):
                print(f"{program}: not the same with {' '.join([level, *names])}")
                failed = True

sys.exit(failed)
