# SPDX-License-Identifier: GPL-2.0-or-later
foreach(level 0 1 2 3 s z)
  execute_process(COMMAND ${COMPILER} cc -O${level} ${SOURCE} -o Sdk.bin COMMAND_ERROR_IS_FATAL ANY)
  execute_process(COMMAND ${RUNNER} Sdk.bin COMMAND_ERROR_IS_FATAL ANY)
endforeach()

# Programs only get what they use, and nothing with -nostdlib.
file(READ Sdk.bin.h header)
if(NOT header MATCHES "FUNCTION_memcpy" OR header MATCHES "FUNCTION_DspWaitForDma")
  message(FATAL_ERROR "wrong contents:\n${header}")
endif()
execute_process(COMMAND ${COMPILER} cc -nostdlib ${SOURCE} -o Without.bin RESULT_VARIABLE result
  ERROR_VARIABLE error)
if(result EQUAL 0 OR NOT error MATCHES "no entry function")
  message(FATAL_ERROR "-nostdlib still links the library: ${error}")
endif()

# The ELF file has the same program.
execute_process(COMMAND ${COMPILER} objcopy Sdk.elf Converted.bin COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files Sdk.bin Converted.bin
  COMMAND_ERROR_IS_FATAL ANY)

# ranlib does not change a library that has its index.
file(COPY_FILE ${LIBRARY} Copy.a)
execute_process(COMMAND ${COMPILER} ranlib Copy.a COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${LIBRARY} Copy.a
  COMMAND_ERROR_IS_FATAL ANY)

# Libraries work without an index too, and ranlib adds it.
if(AR)
  file(REMOVE Copy.a)
  file(GLOB objects ${OBJECTS}/*.o)
  execute_process(COMMAND ${AR} rcS Copy.a ${objects} COMMAND_ERROR_IS_FATAL ANY)
  foreach(step plain indexed)
    execute_process(COMMAND ${COMPILER} cc -nostdlib ${SOURCE} Copy.a -o Sdk.bin
      COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${RUNNER} Sdk.bin COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${COMPILER} ranlib Copy.a COMMAND_ERROR_IS_FATAL ANY)
  endforeach()
endif()
