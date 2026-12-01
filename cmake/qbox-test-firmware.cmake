# LLVM tools assemble and link bare-metal test firmware.
find_program(LLVM_MC llvm-mc HINTS /opt/homebrew/opt/llvm/bin)
find_program(LLD ld.lld HINTS /opt/homebrew/opt/llvm/bin)
find_program(LLVM_OBJCOPY llvm-objcopy HINTS /opt/homebrew/opt/llvm/bin)

if(NOT LLVM_MC OR NOT LLD OR NOT LLVM_OBJCOPY)
    message(FATAL_ERROR
        "Qbox CPU tests require the LLVM toolchain (llvm-mc, ld.lld, llvm-objcopy) "
        "to assemble test firmware. Run scripts/install_dependencies.sh to install "
        "all required dependencies, then re-run cmake.\n"
        "  llvm-mc: ${LLVM_MC}\n  ld.lld: ${LLD}\n  llvm-objcopy: ${LLVM_OBJCOPY}")
endif()

# qbox_build_firmware_bin(<name> <arch> <src_dir> [EXTRA_LD_ARGS ...])
#
# Assembles <src_dir>/<name>.S with llvm-mc, links it with ld.lld using
# <src_dir>/<name>.ld, and objcopies the result to a raw .bin. Creates a
# custom target <name>-firmware that depends on the .bin.
#
# <arch> is passed to `llvm-mc -arch=` (e.g. aarch64, hexagon, riscv32).
# EXTRA_LD_ARGS can supply additional `ld.lld` flags such as `--defsym`.
function(qbox_build_firmware_bin name arch src_dir)
    cmake_parse_arguments(FW "" "" "EXTRA_LD_ARGS" ${ARGN})

    # Accept either name.S or name.s
    if(EXISTS "${src_dir}/${name}.S")
        set(src "${src_dir}/${name}.S")
    elseif(EXISTS "${src_dir}/${name}.s")
        set(src "${src_dir}/${name}.s")
    else()
        message(FATAL_ERROR "qbox_build_firmware_bin: no ${name}.S or ${name}.s in ${src_dir}")
    endif()

    # Prefer a per-firmware linker script; fall back to a shared firmware.ld
    # in the same directory so tests that share the same layout don't need
    # a duplicated .ld file each.
    if(EXISTS "${src_dir}/${name}.ld")
        set(ld_script "${src_dir}/${name}.ld")
    elseif(EXISTS "${src_dir}/firmware.ld")
        set(ld_script "${src_dir}/firmware.ld")
    else()
        message(FATAL_ERROR "qbox_build_firmware_bin: no ${name}.ld or firmware.ld in ${src_dir}")
    endif()
    set(obj "${CMAKE_CURRENT_BINARY_DIR}/${name}.o")
    set(elf "${CMAKE_CURRENT_BINARY_DIR}/${name}.elf")
    set(bin "${CMAKE_CURRENT_BINARY_DIR}/${name}.bin")

    set(mc_triple_args "-arch=${arch}" -filetype=obj)
    if("${arch}" STREQUAL "aarch64")
        list(APPEND mc_triple_args -triple=aarch64-none-elf)
        set(lld_emulation aarch64elf)
    elseif("${arch}" STREQUAL "thumb")
        set(lld_emulation armelf)
    elseif("${arch}" STREQUAL "hexagon")
        set(lld_emulation hexagonelf)
    elseif("${arch}" STREQUAL "riscv32")
        set(lld_emulation elf32lriscv)
    elseif("${arch}" STREQUAL "riscv64")
        set(lld_emulation elf64lriscv)
    else()
        message(FATAL_ERROR "qbox_build_firmware_bin: unsupported arch '${arch}'")
    endif()

    # On MSYS2/Windows, ld.lld defaults to PE-COFF and ignores -flavor gnu,
    # so an explicit -m <emulation> is required to force ELF/GNU mode.
    # Linux/macOS ld.lld already defaults to ELF and older LLDs (e.g.
    # Ubuntu's llvm-18) don't even know some of the ELF emulation names
    # (hexagonelf lands first), so we only pass -m on Windows.
    if(WIN32)
        set(lld_mode_args -m ${lld_emulation})
    else()
        set(lld_mode_args)
    endif()

    get_filename_component(src_name "${src}" NAME)
    add_custom_command(
        OUTPUT ${obj}
        COMMAND ${LLVM_MC} ${mc_triple_args} ${src} -o ${obj}
        DEPENDS ${src}
        COMMENT "Assembling ${src_name}"
    )

    add_custom_command(
        OUTPUT ${elf}
        COMMAND ${LLD} ${lld_mode_args} -T ${ld_script} ${obj} ${FW_EXTRA_LD_ARGS} -o ${elf}
        DEPENDS ${obj} ${ld_script}
        COMMENT "Linking ${name}.elf"
    )

    add_custom_command(
        OUTPUT ${bin}
        COMMAND ${LLVM_OBJCOPY} -O binary ${elf} ${bin}
        DEPENDS ${elf}
        COMMENT "Creating ${name}.bin"
    )

    add_custom_target(${name}-firmware DEPENDS ${bin})
endfunction()

# qbox_attach_firmware(<target> <fw_name>)
#
# Wires a pre-built firmware binary (produced by qbox_build_firmware_bin)
# to a test executable: adds the build dependency and defines
# FIRMWARE_BIN_PATH so the test knows where to mmap/load the .bin at runtime.
function(qbox_attach_firmware target fw_name)
    add_dependencies(${target} ${fw_name}-firmware)
    target_compile_definitions(${target} PRIVATE
        FIRMWARE_BIN_PATH="${CMAKE_CURRENT_BINARY_DIR}/${fw_name}.bin")
endfunction()
