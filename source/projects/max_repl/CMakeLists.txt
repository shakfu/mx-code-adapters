# max_repl: console for messages to Max and to patchers. Syntax: max_code_core.
mxcode_add_external(SOURCES max_repl.cpp REPL)
target_link_libraries(max_repl PRIVATE max_code_core)
