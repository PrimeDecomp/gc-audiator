# SPDX-License-Identifier: GPL-2.0-or-later
file(REMOVE Linking1.ll)
foreach(file 1 2)
  execute_process(COMMAND ${COMPILER} cc -c -save-ir ${SOURCES}/Linking${file}.cpp -o Linking${file}.o
    COMMAND_ERROR_IS_FATAL ANY)
endforeach()
file(READ Linking1.ll ir)
if(NOT ir MATCHES "define.*@main")
  message(FATAL_ERROR "-save-ir did not write the IR")
endif()
execute_process(COMMAND ${COMPILER} ld Linking1.o Linking2.o -o Linked.bin
  COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${COMPILER} cc ${SOURCES}/Linking1.cpp Linking2.o -o Mixed.bin
  COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files Linked.bin Mixed.bin
  COMMAND_ERROR_IS_FATAL ANY)

# The header with locations, which has to work in C and with the header of another program.
file(READ Linked.bin.h header)
foreach(line "LINKED_ENTRY 0x0010" "LINKED_VECTOR_CPU_MAIL 0x000e" "LINKED_VARIABLE_gShared 0x0"
    "LINKED_FUNCTION_Second 0x0" "LINKED_PORT_gResults 0x0800" "DSP_IROM_ADDRESS 0x8000")
  if(NOT header MATCHES "#define ${line}")
    message(FATAL_ERROR "the header does not have ${line}:\n${header}")
  endif()
endforeach()
file(WRITE Header.c "#include \"Linked.bin.h\"\n#include \"Mixed.bin.h\"\n"
  "_Static_assert(LINKED_ENTRY == MIXED_ENTRY, \"\");\n")
execute_process(COMMAND ${COMPILER} cc -c Header.c COMMAND_ERROR_IS_FATAL ANY)

execute_process(COMMAND ${RUNNER} Linked.bin 0x0800 5 OUTPUT_VARIABLE output
  COMMAND_ERROR_IS_FATAL ANY)
if(NOT output STREQUAL "0003\n000e\n0008\n002a\n0004\n")
  message(FATAL_ERROR "wrong results:\n${output}")
endif()

function(expect_error message)
  execute_process(COMMAND ${COMPILER} ld ${ARGN} -o Wrong.bin RESULT_VARIABLE result
    ERROR_VARIABLE error)
  if(result EQUAL 0 OR NOT error MATCHES "error: .*${message}")
    message(FATAL_ERROR "expected '${message}', not: ${error}")
  endif()
endfunction()
expect_error("undefined function Second" Linking1.o)
expect_error("is defined in" Linking1.o Linking2.o Linking2.o)
expect_error("is not an object" ${SOURCES}/Linking1.cpp)
