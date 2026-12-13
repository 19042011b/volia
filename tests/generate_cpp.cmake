if(NOT DEFINED FRONTEND OR NOT DEFINED SOURCE OR NOT DEFINED OUTPUT)
    message(FATAL_ERROR "FRONTEND, SOURCE, and OUTPUT are required")
endif()

execute_process(
    COMMAND "${FRONTEND}" --cpp "${SOURCE}"
    OUTPUT_FILE "${OUTPUT}"
    RESULT_VARIABLE result
    ERROR_VARIABLE error_text
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Volia C++ generation failed (${result}): ${error_text}")
endif()
