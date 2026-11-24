# Mixer STM32 firmware.
#
# Cross build (firmware):   cmake --preset firmware && cmake --build --preset firmware
# Host build (unit tests):  cmake --preset host && cmake --build --preset host && ctest --preset host
cmake_minimum_required(VERSION 3.21)

project(mixer_mcu VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON) # GNU extensions: inline asm, ranged initializers

# Firmware version and source commit, captured at configure time.
find_package(Git QUIET)
set(FW_GIT_HASH "unknown")
set(FW_GIT_DIRTY 0)
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short=7 HEAD
                    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    OUTPUT_VARIABLE FW_GIT_HASH OUTPUT_STRIP_TRAILING_WHITESPACE
                    RESULT_VARIABLE git_result ERROR_QUIET)
    if(NOT git_result EQUAL 0)
        set(FW_GIT_HASH "unknown")
    endif()
    execute_process(COMMAND ${GIT_EXECUTABLE} status --porcelain -- .
                    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    OUTPUT_VARIABLE git_status ERROR_QUIET)
    if(NOT git_status STREQUAL "")
        set(FW_GIT_DIRTY 1)
    endif()
endif()
configure_file(src/version.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h @ONLY)

set(WARNINGS -Wall -Wextra -Werror -Wshadow -Wundef -Wstrict-prototypes
             -Wmissing-prototypes -Wpointer-arith -Wdouble-promotion -Wformat=2)

# Hardware-independent sources, built for both the target and the host tests.
set(PORTABLE_SOURCES
    src/controls/conditioning.c
    src/controls/ctl_ids.c
    src/controls/debounce.c
    src/controls/tapers.c
    src/protocol/crc.c
    src/protocol/fixed.c
    src/protocol/frame.c
    src/app/display.c
    src/app/fmt.c
    src/app/midi.c
    src/app/mixer.c
    src/app/regimage.c
    src/app/session.c
    src/app/settings.c
    src/app/tap_tempo.c
    src/drivers/ring.c
)

set(PORTABLE_INCLUDES
    src
    src/app
    src/controls
    src/drivers
    src/protocol
)

if(CMAKE_CROSSCOMPILING)
    # ------------------------------------------------------------ Firmware
    set(CPU_FLAGS -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
    set(LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/linker/stm32f446re.ld)

    add_executable(mixer_mcu
        ${PORTABLE_SOURCES}
        src/device/startup_stm32f446.c
        src/drivers/adc.c
        src/drivers/board.c
        src/drivers/flash.c
        src/drivers/spi.c
        src/drivers/system.c
        src/drivers/uart.c
        src/protocol/link.c
        src/app/console.c
        src/app/main.c
    )
    set_target_properties(mixer_mcu PROPERTIES SUFFIX ".elf")
    target_include_directories(mixer_mcu PRIVATE ${PORTABLE_INCLUDES} src/device
                               ${CMAKE_CURRENT_BINARY_DIR}/generated)
    target_compile_options(mixer_mcu PRIVATE ${CPU_FLAGS} ${WARNINGS}
        -O2 -g3 -ffunction-sections -fdata-sections -fno-common)
    target_link_options(mixer_mcu PRIVATE ${CPU_FLAGS}
        -T${LINKER_SCRIPT} -nostartfiles --specs=nano.specs --specs=nosys.specs
        -Wl,--gc-sections -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/mixer_mcu.map
        -Wl,--print-memory-usage -Wl,--no-warn-rwx-segments)
    set_target_properties(mixer_mcu PROPERTIES LINK_DEPENDS ${LINKER_SCRIPT})
    target_link_libraries(mixer_mcu PRIVATE m)

    add_custom_command(TARGET mixer_mcu POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:mixer_mcu> ${CMAKE_CURRENT_BINARY_DIR}/mixer_mcu.hex
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:mixer_mcu> ${CMAKE_CURRENT_BINARY_DIR}/mixer_mcu.bin
        COMMAND ${CMAKE_SIZE} $<TARGET_FILE:mixer_mcu>
        COMMENT "Writing mixer_mcu.hex and mixer_mcu.bin")
else()
    # ---------------------------------------------------------- Host tests
    enable_testing()
    add_executable(unit_tests
        ${PORTABLE_SOURCES}
        tests/test_main.c
        tests/test_conditioning.c
        tests/test_display.c
        tests/test_fmt.c
        tests/test_mixer.c
        tests/test_protocol.c
        tests/test_session.c
        tests/test_tap_tempo.c
        tests/test_tapers.c
        tests/fake_fpga.c
    )
    target_include_directories(unit_tests PRIVATE ${PORTABLE_INCLUDES} tests)
    target_compile_options(unit_tests PRIVATE ${WARNINGS} -O1 -g)
    if(NOT WIN32)
        target_link_libraries(unit_tests PRIVATE m)
    endif()
    add_test(NAME unit_tests COMMAND unit_tests)
endif()
