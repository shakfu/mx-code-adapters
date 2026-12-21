# joy_code: editor for [joy], [joy~] and [dsp_graph~] on mxcode, two dialects.
# Links neither Joy nor MSP: it emits `code` messages.
file(GLOB JOY_CODE_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp)
# A host that keeps tree-sitter-joy elsewhere sets this (joy-max: inside its Joy tree).
if (NOT DEFINED JOY_CODE_TREE_SITTER_JOY)
    set(JOY_CODE_TREE_SITTER_JOY ${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/tree-sitter-joy/src)
endif ()
mxcode_add_external(
    SOURCES joy_code.cpp
    CORE_SOURCES joy_syntax.cpp
    GRAMMARS ${JOY_CODE_TREE_SITTER_JOY} ${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/tree-sitter-joydsp/src
    TESTS ${JOY_CODE_TESTS})
# A host with its own examples/ sets this, so the test follows those files.
if (NOT DEFINED JOY_CODE_EXAMPLES_DIR)
    set(JOY_CODE_EXAMPLES_DIR ${CMAKE_CURRENT_SOURCE_DIR}/tests/examples)
endif ()
target_compile_definitions(joy_code_tests PRIVATE JOY_CODE_EXAMPLES_DIR="${JOY_CODE_EXAMPLES_DIR}")

# In joy-max: fail when vocab/ lags the Joy primitive table or libdsp's builtins.
if (TARGET joy_generated AND TARGET dsp)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_executable(joy_code_dump_dsp_words tools/dump_dsp_words.c)
    target_link_libraries(joy_code_dump_dsp_words PRIVATE dsp)
    add_dependencies(joy_code_dump_dsp_words joy_generated)
    add_test(NAME joy_code_vocab COMMAND ${CMAKE_COMMAND}
        -DPYTHON=${Python3_EXECUTABLE}
        -DTABLE=${CMAKE_BINARY_DIR}/joy_generated/table.c
        -DDUMP=$<TARGET_FILE:joy_code_dump_dsp_words>
        -DVOCAB=${CMAKE_CURRENT_SOURCE_DIR}/vocab
        -DOUT=${CMAKE_CURRENT_BINARY_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_vocab.cmake)
endif ()
