include("${CMAKE_CURRENT_LIST_DIR}/rule.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/file.cmake")

set(mailbox_default_library_list )

# Handle files with suffix (s|as|asm|AS|ASM|As|aS|Asm), for group default-XC8
if(mailbox_default_default_XC8_FILE_TYPE_assemble)
add_library(mailbox_default_default_XC8_assemble OBJECT ${mailbox_default_default_XC8_FILE_TYPE_assemble})
    mailbox_default_default_XC8_assemble_rule(mailbox_default_default_XC8_assemble)
    list(APPEND mailbox_default_library_list "$<TARGET_OBJECTS:mailbox_default_default_XC8_assemble>")

endif()

# Handle files with suffix S, for group default-XC8
if(mailbox_default_default_XC8_FILE_TYPE_assemblePreprocess)
add_library(mailbox_default_default_XC8_assemblePreprocess OBJECT ${mailbox_default_default_XC8_FILE_TYPE_assemblePreprocess})
    mailbox_default_default_XC8_assemblePreprocess_rule(mailbox_default_default_XC8_assemblePreprocess)
    list(APPEND mailbox_default_library_list "$<TARGET_OBJECTS:mailbox_default_default_XC8_assemblePreprocess>")

endif()

# Handle files with suffix [cC], for group default-XC8
if(mailbox_default_default_XC8_FILE_TYPE_compile)
add_library(mailbox_default_default_XC8_compile OBJECT ${mailbox_default_default_XC8_FILE_TYPE_compile})
    mailbox_default_default_XC8_compile_rule(mailbox_default_default_XC8_compile)
    list(APPEND mailbox_default_library_list "$<TARGET_OBJECTS:mailbox_default_default_XC8_compile>")

endif()


# Main target for this project
add_executable(mailbox_default_image_Lm4p8RtW ${mailbox_default_library_list})

set_target_properties(mailbox_default_image_Lm4p8RtW PROPERTIES
    OUTPUT_NAME "default"
    SUFFIX ".elf"
    ADDITIONAL_CLEAN_FILES "${output_extensions}"
    RUNTIME_OUTPUT_DIRECTORY "${mailbox_default_output_dir}")
target_link_libraries(mailbox_default_image_Lm4p8RtW PRIVATE ${mailbox_default_default_XC8_FILE_TYPE_link})

# Add the link options from the rule file.
mailbox_default_link_rule( mailbox_default_image_Lm4p8RtW)


