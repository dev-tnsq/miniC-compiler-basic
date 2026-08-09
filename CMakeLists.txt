cmake_minimum_required(VERSION 3.20)
project(MiniCCompiler LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT DEFINED ENV{LLVM_DIR})
  set(LLVM_DIR "/opt/homebrew/Cellar/llvm/22.1.5/lib/cmake/llvm" CACHE PATH
      "Path to LLVM's LLVMConfig.cmake")
endif()

find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "LLVM cmake dir: ${LLVM_DIR}")

set(MINIC_SOURCES
  src/Token.cpp
  src/Lexer.cpp
  src/AST.cpp
  src/Parser.cpp
  src/SemanticAnalyzer.cpp
  src/CodeGen.cpp
  src/CfgDump.cpp
)

add_library(minic_core STATIC ${MINIC_SOURCES})
target_include_directories(minic_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_include_directories(minic_core SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})

# Homebrew's LLVM is built as a single shared libLLVM.dylib, so linking the
# `LLVM` imported target provides every component (IR, passes, all targets).
target_link_libraries(minic_core PUBLIC LLVM)

add_executable(minic src/main.cpp)
target_link_libraries(minic PRIVATE minic_core)

add_executable(cfgviz tools/cfgviz.cpp)
target_link_libraries(cfgviz PRIVATE minic_core)

enable_testing()
add_subdirectory(tests)
