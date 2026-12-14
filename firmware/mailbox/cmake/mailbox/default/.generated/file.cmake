# The following variables contains the files used by the different stages of the build process.
set(mailbox_default_default_XC8_FILE_TYPE_assemble)
set_source_files_properties(${mailbox_default_default_XC8_FILE_TYPE_assemble} PROPERTIES LANGUAGE ASM)

# For assembly files, add "." to the include path for each file so that .include with a relative path works
foreach(source_file ${mailbox_default_default_XC8_FILE_TYPE_assemble})
        set_source_files_properties(${source_file} PROPERTIES INCLUDE_DIRECTORIES "$<PATH:NORMAL_PATH,$<PATH:REMOVE_FILENAME,${source_file}>>")
endforeach()

set(mailbox_default_default_XC8_FILE_TYPE_assemblePreprocess)
set_source_files_properties(${mailbox_default_default_XC8_FILE_TYPE_assemblePreprocess} PROPERTIES LANGUAGE ASM)

# For assembly files, add "." to the include path for each file so that .include with a relative path works
foreach(source_file ${mailbox_default_default_XC8_FILE_TYPE_assemblePreprocess})
        set_source_files_properties(${source_file} PROPERTIES INCLUDE_DIRECTORIES "$<PATH:NORMAL_PATH,$<PATH:REMOVE_FILENAME,${source_file}>>")
endforeach()

set(mailbox_default_default_XC8_FILE_TYPE_compile
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../nvm.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../packet.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../radio.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../strip.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../xtea.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../../common/strip_frame.c")
set_source_files_properties(${mailbox_default_default_XC8_FILE_TYPE_compile} PROPERTIES LANGUAGE C)
set(mailbox_default_default_XC8_FILE_TYPE_link)
set(mailbox_default_image_name "default.elf")
set(mailbox_default_image_base_name "default")

# The output directory of the final image.
set(mailbox_default_output_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../../out/mailbox")

# The full path to the final image.
set(mailbox_default_full_path_to_image ${mailbox_default_output_dir}/${mailbox_default_image_name})

# Potential output file extensions
set(output_extensions
    .hex
    .hxl
    .mum
    .o
    .sdb
    .sym
    .cmf)
list(TRANSFORM output_extensions PREPEND "${mailbox_default_output_dir}/${mailbox_default_image_base_name}")
