# SPDX-License-Identifier: GPL-2.0-or-later
string(CONCAT expected
  "12345678" "02ff0000" "02ff0000" "02ff0000" "02ff0000" "02ff0000" "02ff0000" "02ff0000"
  "8f00"         # 10: set40
  "009200ff"     # 11: lri $CR, #0x00ff
  "02bf0028"     # 13: call WaitForMail
  "00c5ffff"     # 15: lr $IX1, @CMBL
  "0380abcd"     # 17: cmpi $AC1.M, #0xabcd
  "02940013"     # 19: jnz 0x0013
  "1fdf"         # 1b: mrr $AC0.M, $AC1.M
  "02600010"     # 1c: ori $AC0.M, #0x0010
  "02c00004"     # 1e: andcf $AC0.M, #0x0004
  "029d8000"     # 20: jlz Reset
  "16fc8001"     # 22: si @DMBH, #0x8001
  "2efd"         # 24: srs @DMBL, $AC0.M
  "00f8ffcd"     # 25: sr @DSPA, $AX0.L
  "0021"         # 27: halt
  "27fe"         # 28: lrs $AC1.M, @CMBH
  "03c08000"     # 29: andcf $AC1.M, #0x8000
  "029c0028"     # 2b: jlnz 0x0028
  "02df"         # 2d: ret
  "00000000")
foreach(level 1 2 s z)
  execute_process(COMMAND ${COMPILER} cc -O${level} ${SOURCE} -o ${PROGRAM}
    COMMAND_ERROR_IS_FATAL ANY)
  file(READ ${PROGRAM} actual HEX)
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "-O${level}:\n${actual}\n${expected}")
  endif()
endforeach()
