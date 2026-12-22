# max_code: editor for messages to Max and to patchers; emits `run` for max_repl.
file(GLOB MAX_CODE_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*_test.cpp)
mxcode_add_external(
    SOURCES max_code.cpp
    CORE_SOURCES max_message.cpp max_syntax.cpp
    TESTS ${MAX_CODE_TESTS})
