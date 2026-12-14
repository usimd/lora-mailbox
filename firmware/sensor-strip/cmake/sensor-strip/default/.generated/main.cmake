include("${CMAKE_CURRENT_LIST_DIR}/rule.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/file.cmake")

set(sensor_strip_default_library_list )

# Handle files with suffix (s|as|asm|AS|ASM|As|aS|Asm), for group default-XC8
if(sensor_strip_default_default_XC8_FILE_TYPE_assemble)
add_library(sensor_strip_default_default_XC8_assemble OBJECT ${sensor_strip_default_default_XC8_FILE_TYPE_assemble})
    sensor_strip_default_default_XC8_assemble_rule(sensor_strip_default_default_XC8_assemble)
    list(APPEND sensor_strip_default_library_list "$<TARGET_OBJECTS:sensor_strip_default_default_XC8_assemble>")

endif()

# Handle files with suffix S, for group default-XC8
if(sensor_strip_default_default_XC8_FILE_TYPE_assemblePreprocess)
add_library(sensor_strip_default_default_XC8_assemblePreprocess OBJECT ${sensor_strip_default_default_XC8_FILE_TYPE_assemblePreprocess})
    sensor_strip_default_default_XC8_assemblePreprocess_rule(sensor_strip_default_default_XC8_assemblePreprocess)
    list(APPEND sensor_strip_default_library_list "$<TARGET_OBJECTS:sensor_strip_default_default_XC8_assemblePreprocess>")

endif()

# Handle files with suffix [cC], for group default-XC8
if(sensor_strip_default_default_XC8_FILE_TYPE_compile)
add_library(sensor_strip_default_default_XC8_compile OBJECT ${sensor_strip_default_default_XC8_FILE_TYPE_compile})
    sensor_strip_default_default_XC8_compile_rule(sensor_strip_default_default_XC8_compile)
    list(APPEND sensor_strip_default_library_list "$<TARGET_OBJECTS:sensor_strip_default_default_XC8_compile>")

endif()


# Main target for this project
add_executable(sensor_strip_default_image_Xb3k9QmZ ${sensor_strip_default_library_list})

set_target_properties(sensor_strip_default_image_Xb3k9QmZ PROPERTIES
    OUTPUT_NAME "default"
    SUFFIX ".elf"
    ADDITIONAL_CLEAN_FILES "${output_extensions}"
    RUNTIME_OUTPUT_DIRECTORY "${sensor_strip_default_output_dir}")
target_link_libraries(sensor_strip_default_image_Xb3k9QmZ PRIVATE ${sensor_strip_default_default_XC8_FILE_TYPE_link})

# Add the link options from the rule file.
sensor_strip_default_link_rule( sensor_strip_default_image_Xb3k9QmZ)


