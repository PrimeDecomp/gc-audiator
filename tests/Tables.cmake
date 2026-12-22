# SPDX-License-Identifier: GPL-2.0-or-later
# Compares a program with the same one in assembly.
execute_process(COMMAND ${ASSEMBLER} ${EXPECTED} -o Expected.bin COMMAND_ERROR_IS_FATAL ANY)
file(READ Expected.bin expected HEX)
string(LENGTH "${expected}" length)
# The spelling of the path must not change the program.
string(REGEX REPLACE "/([^/]*)$" "//\\1" SOURCE "${SOURCE}")
foreach(level 1 2 3 s z)
  execute_process(COMMAND ${COMPILER} cc -O${level} ${SOURCE} -o Tables.bin
    COMMAND_ERROR_IS_FATAL ANY)
  file(READ Tables.bin actual HEX)
  string(SUBSTRING "${actual}" 0 ${length} start)
  string(SUBSTRING "${actual}" ${length} -1 rest)
  if(NOT start STREQUAL expected OR NOT rest MATCHES "^0*$")
    message(FATAL_ERROR "-O${level}:\n${expected}\n${actual}")
  endif()
endforeach()
