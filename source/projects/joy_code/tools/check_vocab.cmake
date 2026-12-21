# check_vocab.cmake -- fails when vocab/*.inc differ from what the host's Joy
# table (gen_joy_words.py) and libdsp (dump_dsp_words) produce.
# -D PYTHON, TABLE, DUMP, VOCAB, OUT
execute_process(COMMAND ${PYTHON} ${CMAKE_CURRENT_LIST_DIR}/gen_joy_words.py ${TABLE} ${OUT}/joy_words.inc
    RESULT_VARIABLE r)
if (r)
    message(FATAL_ERROR "gen_joy_words.py failed: ${r}")
endif ()
execute_process(COMMAND ${DUMP} OUTPUT_FILE ${OUT}/dsp_words.inc RESULT_VARIABLE r)
if (r)
    message(FATAL_ERROR "dump_dsp_words failed: ${r}")
endif ()
foreach (f joy_words.inc dsp_words.inc)
    execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${OUT}/${f} ${VOCAB}/${f} RESULT_VARIABLE r)
    if (r)
        message(FATAL_ERROR "vocab/${f} is stale: copy ${OUT}/${f} over it")
    endif ()
endforeach ()
