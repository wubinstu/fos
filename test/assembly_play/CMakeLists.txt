

# 这个目录用于在当前 x64 Linux 上运行和观察内联汇编。
# 不使用内核目标的 -m32/-ffreestanding/-nostdlib，保留 libc 和系统调用。
set(ASSEMBLY_PLAY_COMPILE_FLAGS
    -m64
    -g
    -O0
    -fno-pie
    "-I${CMAKE_CURRENT_SOURCE_DIR}"
)
set(ASSEMBLY_PLAY_LINK_FLAGS
    -m64
    -no-pie
)
set(ASSEMBLY_PLAY_ASM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/asm")
file(MAKE_DIRECTORY "${ASSEMBLY_PLAY_ASM_DIR}")

file(GLOB ASSEMBLY_PLAY_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
)
list(SORT ASSEMBLY_PLAY_SOURCES)

foreach(SOURCE_FILE IN LISTS ASSEMBLY_PLAY_SOURCES)
    get_filename_component(SOURCE_NAME "${SOURCE_FILE}" NAME_WLE)
    set(TARGET_NAME "assembly_play_${SOURCE_NAME}")
    set(ASM_FILE "${ASSEMBLY_PLAY_ASM_DIR}/${SOURCE_NAME}.s")

    add_executable(${TARGET_NAME} "${SOURCE_FILE}")
    set_target_properties(${TARGET_NAME} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    )
    target_compile_options(${TARGET_NAME} PRIVATE
        ${ASSEMBLY_PLAY_COMPILE_FLAGS}
    )
    target_link_options(${TARGET_NAME} PRIVATE
        ${ASSEMBLY_PLAY_LINK_FLAGS}
    )

    # 单独执行到汇编生成阶段。参数与上面的可执行文件保持一致，
    # 因此这里观察到的是当前 x64 Linux 程序实际采用的编译结果。
    add_custom_command(
        OUTPUT "${ASM_FILE}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${ASSEMBLY_PLAY_ASM_DIR}"
        COMMAND "${CMAKE_C_COMPILER}"
            ${CMAKE_C_FLAGS}
            ${ASSEMBLY_PLAY_COMPILE_FLAGS}
            -S
            "${SOURCE_FILE}"
            -o "${ASM_FILE}"
        DEPENDS "${SOURCE_FILE}"
        COMMENT "Generating ${SOURCE_NAME}.s for inline-assembly inspection"
        VERBATIM
    )

    set(ASM_TARGET_NAME "${TARGET_NAME}_asm")
    add_custom_target(${ASM_TARGET_NAME} DEPENDS "${ASM_FILE}")
    add_dependencies(${TARGET_NAME} ${ASM_TARGET_NAME})
endforeach()

# 在目标执行时动态扫描，而不是 configure 时扫描，这样新生成的 .s
# 以及以后新增练习文件生成的 .s 都能被清理。
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/clean_assembly_play.cmake" [=[
file(GLOB GENERATED_ASM_FILES "${SOURCE_DIR}/asm/*.s")
if(GENERATED_ASM_FILES)
    file(REMOVE ${GENERATED_ASM_FILES})
endif()
]=])

add_custom_target(assembly-play-clean
    COMMAND "${CMAKE_COMMAND}"
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        -P "${CMAKE_CURRENT_BINARY_DIR}/clean_assembly_play.cmake"
    COMMENT "Cleaning generated assembly_play .s files"
    VERBATIM
)
