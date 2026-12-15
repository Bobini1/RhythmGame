cmake_minimum_required(VERSION 3.14)

macro(default name)
  if(NOT DEFINED "${name}")
    set("${name}" "${ARGN}")
  endif()
endmacro()

default(FORMAT_COMMAND clang-format)
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/format-patterns.txt" PATTERNS)
default(FIX NO)

set(flag --dry-run --Werror --ferror-limit=1)
if(FIX)
  set(flag -i)
endif()

file(GLOB_RECURSE files RELATIVE "${CMAKE_SOURCE_DIR}" ${PATTERNS})
if(NOT files)
  message(FATAL_ERROR "Run the format check from the project root.")
endif()
execute_process(
    COMMAND "${FORMAT_COMMAND}" --style=file ${flag} ${files}
    RESULT_VARIABLE result
)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "clang-format failed. Run the format-fix target to apply formatting.")
endif()
