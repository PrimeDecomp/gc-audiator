# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.25)
project(gc-audiator VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(GNUInstallDirs)

# LLVM only accepts requests for its exact minor version.
find_package(LLVM REQUIRED CONFIG)
if(NOT LLVM_VERSION_MAJOR EQUAL 23)
  message(FATAL_ERROR "LLVM 23 is needed, but ${LLVM_DIR} has ${LLVM_VERSION}")
endif()
find_package(Clang REQUIRED CONFIG)
option(GC_AUDIATOR_STATIC_LLVM "Link LLVM statically and install what is needed to run without it" OFF)

# The library: Clang set up for the DSP.
add_library(DspCompiler STATIC
  src/DspCompiler/Attributes.cpp
  src/DspCompiler/Backend.cpp
  src/DspCompiler/CDspTargetInfo.cpp
  src/DspCompiler/CElfWriter.cpp
  src/DspCompiler/CEmitter.cpp
  src/DspCompiler/CLibrary.cpp
  src/DspCompiler/Frontend.cpp
  src/DspCompiler/Linker.cpp
  src/DspCompiler/Object.cpp
  src/DspCompiler/SProgram.cpp
)
target_include_directories(DspCompiler PUBLIC include)
target_include_directories(DspCompiler SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS} ${CLANG_INCLUDE_DIRS})
target_compile_definitions(DspCompiler PRIVATE
  CLANG_RESOURCE_DIR="${LLVM_LIBRARY_DIR}/clang/${LLVM_VERSION_MAJOR}")
if(GC_AUDIATOR_STATIC_LLVM)
  # Clang's static libraries may still want the shared LLVM.
  foreach(target ${CLANG_EXPORTED_TARGETS})
    if(TARGET ${target})
      get_target_property(libraries ${target} INTERFACE_LINK_LIBRARIES)
    endif()
    if(TARGET ${target} AND libraries)
      list(REMOVE_ITEM libraries LLVM "\$<LINK_ONLY:LLVM>")
      set_target_properties(${target} PROPERTIES INTERFACE_LINK_LIBRARIES "${libraries}")
    endif()
  endforeach()
  llvm_map_components_to_libnames(llvm_libraries abi core coverage demangle frontenddriver
    frontendhlsl frontendopenmp irreader lto object option passes support targetparser
    transformutils windowsdriver)
  target_link_libraries(DspCompiler PUBLIC clangCodeGen clangFrontend ${llvm_libraries})
else()
  target_link_libraries(DspCompiler PUBLIC clang-cpp LLVM)
endif()

# One program holds every tool and picks one by its own file name.
add_executable(gc-audiator
  src/Driver.cpp
  src/Tools/ArchiveTools.cpp
  src/Tools/CompilerTool.cpp
  src/Tools/IrTool.cpp
  src/Tools/LinkerTool.cpp
  src/Tools/ObjcopyTool.cpp
  src/Tools/Output.cpp
  src/Tools/Sdk.cpp
  src/Tools/SourceOptions.cpp
)
target_compile_definitions(gc-audiator PRIVATE GC_AUDIATOR_VERSION="${PROJECT_VERSION}"
  GC_AUDIATOR_SDK="${CMAKE_CURRENT_SOURCE_DIR}/sdk/include")
target_link_libraries(gc-audiator PRIVATE DspCompiler)

# Like LLVM, whose classes the sources derive from.
set(rtti_option "")
if(NOT LLVM_ENABLE_RTTI)
  set(rtti_option $<IF:$<BOOL:${MSVC}>,/GR-,-fno-rtti>)
endif()
foreach(target DspCompiler gc-audiator)
  # clang-cl's -Wall is every warning that exists; /W4 is -Wall -Wextra.
  target_compile_options(${target} PRIVATE $<IF:$<BOOL:${MSVC}>,/W4,-Wall;-Wextra>
    -Wno-unused-parameter ${rtti_option})
endforeach()

install(TARGETS gc-audiator)
install(DIRECTORY sdk/include DESTINATION ${CMAKE_INSTALL_DATADIR}/gc-audiator)
set(suffix ${CMAKE_EXECUTABLE_SUFFIX})
foreach(tool gc-dspcc gc-dspld gc-dspar gc-dspranlib gc-dspobjcopy gc-dspir)
  add_custom_command(TARGET gc-audiator POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E create_hardlink $<TARGET_FILE_NAME:gc-audiator> ${tool}${suffix}
            || ${CMAKE_COMMAND} -E copy $<TARGET_FILE_NAME:gc-audiator> ${tool}${suffix}
    WORKING_DIRECTORY $<TARGET_FILE_DIR:gc-audiator>
    VERBATIM
  )
  if(UNIX)
    install(CODE "file(CREATE_LINK gc-audiator
      \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/${tool}\" SYMBOLIC)")
  else()
    install(PROGRAMS $<TARGET_FILE_DIR:gc-audiator>/${tool}${suffix}
      DESTINATION ${CMAKE_INSTALL_BINDIR})
  endif()
endforeach()
if(GC_AUDIATOR_STATIC_LLVM)
  # Those for any target. The others are for the instructions of processors.
  set(clang_headers ${LLVM_LIBRARY_DIR}/clang/${LLVM_VERSION_MAJOR}/include)
  file(GLOB clang_headers ${clang_headers}/std*.h ${clang_headers}/__std*.h
    ${clang_headers}/float.h ${clang_headers}/__float*.h ${clang_headers}/inttypes.h
    ${clang_headers}/iso646.h ${clang_headers}/limits.h ${clang_headers}/tgmath.h)
  install(FILES ${clang_headers} DESTINATION ${CMAKE_INSTALL_DATADIR}/gc-audiator/clang/include)
  install(FILES LICENSE-LLVM DESTINATION ${CMAKE_INSTALL_DATADIR}/gc-audiator)
endif()

# The SDK's library, which programs are linked with. Libraries only give programs what they use.
file(GLOB_RECURSE headers CONFIGURE_DEPENDS sdk/include/*.h sdk/include/*.hpp)
foreach(name Dma Mail Memory Program Startup)
  set(object ${CMAKE_CURRENT_BINARY_DIR}/sdk/${name}.o)
  add_custom_command(OUTPUT ${object}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/sdk
    COMMAND gc-audiator cc -Os -c ${CMAKE_CURRENT_SOURCE_DIR}/sdk/src/${name}.c -o ${object}
    DEPENDS gc-audiator sdk/src/${name}.c ${headers}
    VERBATIM)
  list(APPEND objects ${object})
endforeach()
set(library ${CMAKE_CURRENT_BINARY_DIR}/libdsp.a)
add_custom_command(OUTPUT ${library}
  COMMAND ${CMAKE_COMMAND} -E rm -f ${library}
  COMMAND gc-audiator ar rcs ${library} ${objects}
  DEPENDS gc-audiator ${objects}
  VERBATIM)
add_custom_target(sdk ALL DEPENDS ${library})
install(FILES ${library} DESTINATION ${CMAKE_INSTALL_DATADIR}/gc-audiator/lib)

include(CTest)
if(BUILD_TESTING)
  add_test(NAME Target COMMAND gc-audiator ir ${CMAKE_CURRENT_SOURCE_DIR}/tests/Target.cpp)
  set_tests_properties(Target PROPERTIES PASS_REGULAR_EXPRESSION "E-p:16:16.*define.*@Mix")
  add_test(NAME SyntaxError COMMAND gc-audiator ir ${CMAKE_CURRENT_SOURCE_DIR}/tests/SyntaxError.cpp)
  set_tests_properties(SyntaxError PROPERTIES PASS_REGULAR_EXPRESSION "error: expected")
  # The C++ headers have to refuse an SDK of another version.
  file(COPY sdk/include/ DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/other-sdk)
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/other-sdk/Dsp/Version.h "#define DSP_SDK_VERSION 0\n")
  add_test(NAME BindingVersion COMMAND gc-audiator cc -I ${CMAKE_CURRENT_BINARY_DIR}/other-sdk
    -c ${CMAKE_CURRENT_SOURCE_DIR}/tests/Sdk.cpp -o ${CMAKE_CURRENT_BINARY_DIR}/Sdk.o)
  set_tests_properties(BindingVersion PROPERTIES
    PASS_REGULAR_EXPRESSION "headers do not match the SDK")

  # Programs that have to be rejected, and why.
  foreach(test
      "1=must be a function without parameters or result"
      "2=needs a constant from 1 to 7"
      "3=must be a variable of a function, or a volatile one"
      "4=is in the data memory that variables use"
      "5=interrupt handlers cannot be called"
      "6=interrupt 7 has several handlers"
      "7=recursion is not supported"
      "8=cannot address single bytes"
      "9=undefined function"
      "10=a port cannot have an initial value"
      "11=does not know the name .CMBX."
      "12=needs the name of a register"
      "13=does not set up global variables")
    string(REGEX MATCH "^([0-9]+)=(.*)$" _ "${test}")
    set(message ${CMAKE_MATCH_2})
    set(number ${CMAKE_MATCH_1})
    add_test(NAME Error${number} COMMAND gc-audiator cc -DCASE=${number}
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/Errors.cpp -o ${CMAKE_CURRENT_BINARY_DIR}/Errors.bin)
    set_tests_properties(Error${number} PROPERTIES PASS_REGULAR_EXPRESSION "error: .*${message}")
  endforeach()
  add_test(NAME FileName COMMAND $<TARGET_FILE_DIR:gc-audiator>/gc-dspir${suffix}
    -O0 -DX=1 ${CMAKE_CURRENT_SOURCE_DIR}/tests/Target.cpp)
  set_tests_properties(FileName PROPERTIES PASS_REGULAR_EXPRESSION "define.*@Mix")
endif()

# The tracer and these tests run programs in Dolphin's DSP interpreter, which gc-dspassembler has for its
# own tests. The tracer also uses its disassembler.
set(GC_DSPASSEMBLER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../gc-dspassembler
  CACHE PATH "Source of gc-dspassembler, to trace and test compiled programs")
set(has_interpreter FALSE)
if(EXISTS ${GC_DSPASSEMBLER_DIR}/extern/dolphin-dsp/CMakeLists.txt)
  set(has_interpreter TRUE)
  add_subdirectory(${GC_DSPASSEMBLER_DIR} gc-dspassembler EXCLUDE_FROM_ALL)
  add_subdirectory(${GC_DSPASSEMBLER_DIR}/extern/dolphin-dsp dolphin-dsp)
  add_executable(gc-dsptrace src/Tracer/Main.cpp ${GC_DSPASSEMBLER_DIR}/tests/CDspMachine.cpp)
  target_include_directories(gc-dsptrace PRIVATE ${GC_DSPASSEMBLER_DIR}/tests)
  target_link_libraries(gc-dsptrace PRIVATE DspCompiler DspAssembler DolphinDsp)
  target_compile_options(gc-dsptrace PRIVATE ${rtti_option})
  install(TARGETS gc-dsptrace)
endif()
if(BUILD_TESTING AND has_interpreter)
  add_test(NAME Tracer COMMAND gc-dsptrace -limit 100 -function _start
    ${CMAKE_CURRENT_BINARY_DIR}/Interrupt.elf)
  set_tests_properties(Tracer PROPERTIES DEPENDS Interrupt
    PASS_REGULAR_EXPRESSION "0010  _start.0  *set16")
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_executable(Assemble tests/Assemble.cpp)
    target_link_libraries(Assemble PRIVATE DspAssembler)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests/Tables)
    add_test(NAME Tables COMMAND ${CMAKE_COMMAND} -DCOMPILER=$<TARGET_FILE:gc-audiator>
      -DASSEMBLER=$<TARGET_FILE:Assemble> -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/Tables.c
      -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/Tables.ds
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/Tables.cmake
      WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests/Tables)
    add_test(NAME Instructions COMMAND Python3::Interpreter
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/instructions.py $<TARGET_FILE:gc-audiator>
      $<TARGET_FILE:Assemble> ${CMAKE_CURRENT_SOURCE_DIR}/sdk/include/Dsp
      ${CMAKE_CURRENT_BINARY_DIR})
    add_executable(Disassemble tests/Disassemble.cpp)
    target_link_libraries(Disassemble PRIVATE DspAssembler)
    add_test(NAME RoundTrip COMMAND Python3::Interpreter
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/ds2c.py $<TARGET_FILE:gc-audiator>
      $<TARGET_FILE:Assemble> $<TARGET_FILE:Disassemble>
      ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/All.bin
      ${CMAKE_CURRENT_BINARY_DIR}/tests/RoundTrip)
    set_tests_properties(RoundTrip PROPERTIES DEPENDS Instructions)
  endif()
  add_executable(RunProgram tests/RunProgram.cpp ${GC_DSPASSEMBLER_DIR}/tests/CDspMachine.cpp)
  target_include_directories(RunProgram PRIVATE ${GC_DSPASSEMBLER_DIR}/tests)
  target_link_libraries(RunProgram PRIVATE DolphinDsp)
  foreach(source Registers.cpp RegistersLocal.c)
    get_filename_component(name ${source} NAME_WE)
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DCOMPILER=$<TARGET_FILE:gc-audiator>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${source}
      -DPROGRAM=${CMAKE_CURRENT_BINARY_DIR}/${name}.bin
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/Registers.cmake)
  endforeach()
  add_test(NAME Linking COMMAND ${CMAKE_COMMAND} -DCOMPILER=$<TARGET_FILE:gc-audiator>
    -DRUNNER=$<TARGET_FILE:RunProgram> -DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/tests
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/Linking.cmake)
  add_executable(RunSdk tests/RunSdk.cpp ${GC_DSPASSEMBLER_DIR}/tests/CDspMachine.cpp)
  target_include_directories(RunSdk PRIVATE ${GC_DSPASSEMBLER_DIR}/tests)
  target_link_libraries(RunSdk PRIVATE DolphinDsp)
  # CMAKE_AR can be llvm-lib, which has other options.
  find_program(GC_AUDIATOR_AR NAMES llvm-ar ar HINTS ${LLVM_TOOLS_BINARY_DIR})
  if(NOT GC_AUDIATOR_AR)
    set(GC_AUDIATOR_AR "")
  endif()
  foreach(source Sdk.cpp SdkC.c)
    get_filename_component(name ${source} NAME_WE)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests/${name})
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DCOMPILER=$<TARGET_FILE:gc-audiator>
      -DRUNNER=$<TARGET_FILE:RunSdk> -DLIBRARY=${library} -DAR=${GC_AUDIATOR_AR}
      -DOBJECTS=${CMAKE_CURRENT_BINARY_DIR}/sdk
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${source}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/Sdk.cmake
      WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/tests/${name})
  endforeach()
  foreach(test Language Overflow Division Interrupt)
    add_executable(${test}Native tests/${test}.cpp)
    set(intervals 0)
    if(test STREQUAL Interrupt)
      set(intervals 211 500 1009)
    endif()
    add_test(NAME ${test} COMMAND ${CMAKE_COMMAND} -DNATIVE=$<TARGET_FILE:${test}Native>
      -DCOMPILER=$<TARGET_FILE:gc-audiator> -DRUNNER=$<TARGET_FILE:RunProgram>
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${test}.cpp
      -DPROGRAM=${CMAKE_CURRENT_BINARY_DIR}/${test}.bin "-DINTERVALS=${intervals}"
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/Compare.cmake)
  endforeach()
endif()
