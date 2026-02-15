# Function to find and copy UF2 to connected Pico in BOOTSEL mode
function(copy_uf2_to_pico TARGET_NAME)
    # Create a CMake script that will run at build time to find and copy UF2
    set(COPY_SCRIPT_PATH "${CMAKE_CURRENT_BINARY_DIR}/copy_uf2_${TARGET_NAME}.cmake")
    
    # Copy the build-time script template
    configure_file(
        "${CMAKE_CURRENT_LIST_DIR}/cmake/copy_uf2_script.cmake"
        "${COPY_SCRIPT_PATH}"
        COPYONLY
    )

    # Add the custom command that runs the script at build time
    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} 
            -D UF2_SOURCE_FILE=$<TARGET_FILE_DIR:${TARGET_NAME}>/${TARGET_NAME}.uf2
            -P "${COPY_SCRIPT_PATH}"
        COMMENT "Looking for Pico BOOTSEL drive and copying ${TARGET_NAME}.uf2"
        VERBATIM
    )
endfunction()