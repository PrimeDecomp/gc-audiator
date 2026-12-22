# SPDX-License-Identifier: GPL-2.0-or-later
# INTERVALS lists after how many instructions to interrupt the DSP; 0 is never.
# Compares what a program computes on the DSP with what NATIVE computes on this computer.
execute_process(COMMAND ${NATIVE} OUTPUT_VARIABLE expected COMMAND_ERROR_IS_FATAL ANY)
foreach(level 0 1 2 3 s z)
  execute_process(COMMAND ${COMPILER} cc -O${level} ${SOURCE} -o ${PROGRAM}
    COMMAND_ERROR_IS_FATAL ANY)
  foreach(interval ${INTERVALS})
    execute_process(COMMAND ${RUNNER} ${PROGRAM} 0xc00 0x200 ${interval} OUTPUT_VARIABLE actual
      COMMAND_ERROR_IS_FATAL ANY)
    if(NOT actual STREQUAL expected)
      message(FATAL_ERROR "different results at -O${level}, interrupted every ${interval}")
    endif()
  endforeach()
endforeach()
