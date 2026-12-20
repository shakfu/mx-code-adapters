# joy_code: editor for [joy], [joy~] and [dsp_graph~] on mxcode, two dialects.
# Links neither Joy nor MSP: it emits `code` messages.
file(GLOB JOY_CODE_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp)
mxcode_add_external(
    SOURCES joy_code.cpp
    CORE_SOURCES joy_syntax.cpp
    GRAMMARS ${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/tree-sitter-joy/src ${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/tree-sitter-joydsp/src
    TESTS ${JOY_CODE_TESTS})
target_compile_definitions(joy_code_tests PRIVATE JOY_CODE_EXAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/examples")
