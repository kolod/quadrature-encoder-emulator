# Build-time script to find Pico BOOTSEL drive and copy UF2
set(UF2_FILE ${UF2_SOURCE_FILE})
set(UF2_DRIVE "")
set(UF2_PATH "")

if(WIN32)
    # Check all possible drive letters for INFO_UF2.TXT
    set(DRIVE_LETTERS A B C D E F G H I J K L M N O P Q R S T U V W X Y Z)
    
    foreach(DRIVE ${DRIVE_LETTERS})
        if(EXISTS "${DRIVE}:/INFO_UF2.TXT")
            set(UF2_DRIVE "${DRIVE}:")
            break()
        endif()
    endforeach()
    
    if(UF2_DRIVE)
        message(STATUS "Found Pico BOOTSEL drive: ${UF2_DRIVE}")
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${UF2_FILE} "${UF2_DRIVE}/"
            RESULT_VARIABLE COPY_RESULT
        )
        if(COPY_RESULT EQUAL 0)
            message(STATUS "Successfully copied UF2 to ${UF2_DRIVE}")
        else()
            message(WARNING "Failed to copy UF2 to ${UF2_DRIVE}")
        endif()
    else()
        message(STATUS "No Pico BOOTSEL drive found. Put Pico in BOOTSEL mode to enable auto-copy.")
    endif()
else()
    # For Unix-like systems, check common mount points
    set(MOUNT_POINTS "/media" "/mnt" "/Volumes")
    
    foreach(MOUNT_BASE ${MOUNT_POINTS})
        if(EXISTS "${MOUNT_BASE}")
            file(GLOB MOUNT_DIRS "${MOUNT_BASE}/*")
            foreach(MOUNT_DIR ${MOUNT_DIRS})
                if(EXISTS "${MOUNT_DIR}/INFO_UF2.TXT")
                    set(UF2_PATH "${MOUNT_DIR}")
                    break()
                endif()
            endforeach()
            if(UF2_PATH)
                break()
            endif()
        endif()
    endforeach()
    
    if(UF2_PATH)
        message(STATUS "Found Pico BOOTSEL mount: ${UF2_PATH}")
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${UF2_FILE} "${UF2_PATH}/"
            RESULT_VARIABLE COPY_RESULT
        )
        if(COPY_RESULT EQUAL 0)
            message(STATUS "Successfully copied UF2 to ${UF2_PATH}")
        else()
            message(WARNING "Failed to copy UF2 to ${UF2_PATH}")
        endif()
    else()
        message(STATUS "No Pico BOOTSEL drive found. Put Pico in BOOTSEL mode to enable auto-copy.")
    endif()
endif()