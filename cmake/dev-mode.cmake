include(cmake/folders.cmake)

include(CTest)
if (BUILD_TESTING)
    add_subdirectory(test)
endif ()

option(RhythmGame_WARNINGS_AS_ERRORS "Reject warnings in hand-written C++" OFF)
if (RhythmGame_WARNINGS_AS_ERRORS)
    include(cmake/warnings.cmake)
endif ()

add_custom_target(
        run-exe
        COMMAND RhythmGame_exe
        VERBATIM
)
add_dependencies(run-exe RhythmGame_exe)

option(BUILD_DOCS "Add the unified Doxygen and QDoc documentation target" OFF)
if (BUILD_DOCS)
    include(cmake/docs.cmake)
endif ()

option(ENABLE_COVERAGE "Enable coverage support separate from CTest's" OFF)
if (ENABLE_COVERAGE)
    include(cmake/coverage.cmake)
endif ()

option(ENABLE_SANITIZERS "Enable sanitizer instrumentation for project targets" OFF)
if (ENABLE_SANITIZERS)
    include(cmake/sanitizers.cmake)
endif ()

option(ENABLE_INCLUDE_WHAT_YOU_USE "Enable include-what-you-use" OFF)
if (ENABLE_INCLUDE_WHAT_YOU_USE)
    include(cmake/include-what-you-use.cmake)
endif ()

include(cmake/lint-targets.cmake)
include(cmake/spell-targets.cmake)

add_folders(Project)
