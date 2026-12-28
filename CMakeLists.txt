cmake_minimum_required(VERSION 3.20)
project(JXCC2y LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(LLVM_DIR "/opt/homebrew/opt/llvm/lib/cmake/llvm")
set(LibEdit_DIR "/opt/homebrew/opt/libedit/lib/cmake/libedit")
find_package(LLVM REQUIRED CONFIG)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
set_source_files_properties(jinx_runtime.c PROPERTIES COMPILE_OPTIONS "-O3")

add_executable(jxcc
    main.cpp
    parser.cpp
    code_generator.cpp
    codegen/expression.cpp
    codegen/control.cpp
    codegen/function.cpp
    codegen/struct.cpp
    codegen/class.cpp
    codegen/method.cpp
    codegen/module.cpp
    codegen/stream.cpp
    codegen/generic.cpp
    codegen/stdfn.cpp
    jinx_runtime.c
)
install(TARGETS jxcc RUNTIME DESTINATION bin)

target_include_directories(jxcc PRIVATE ${LLVM_INCLUDE_DIRS})
target_compile_definitions(jxcc PRIVATE ${LLVM_DEFINITIONS})

separate_arguments(LLVM_SYSTEM_LIBS_LIST NATIVE_COMMAND "${LLVM_SYSTEM_LIBS}")
target_link_libraries(jxcc PRIVATE ${LLVM_AVAILABLE_LIBS} ${LLVM_SYSTEM_LIBS_LIST})