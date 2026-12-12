# All AArch64 CPU tests assemble their firmware with llvm-mc + ld.lld and load
# the resulting .bin at runtime (see load_firmware_binary in test/cpu.h).

# Thin wrapper that pins ARCH=aarch64. Firmware base name is derived from
# the first source file's stem, so call sites only state target, timeout,
# and sources.
function(qbox_add_cpu_aarch64_test target timeout)
    qbox_add_cpu_test(${target} ${timeout} ${ARGN} ARCH aarch64)
endfunction()

qbox_add_cpu_aarch64_test(aarch64-simple-write-test          100 simple-write-test.cc)
qbox_add_cpu_aarch64_test(aarch64-dmi-test                   100 dmi-test.cc)
qbox_add_cpu_aarch64_test(aarch64-dmi-test-concurrent-inval  100 dmi-test-concurrent-inval.cc)
qbox_add_cpu_aarch64_test(aarch64-dmi-test-reset             100 dmi-test-reset.cc)
qbox_add_cpu_aarch64_test(aarch64-ld-st-excl-fail-test       100 ld-st-excl-fail.cc)
qbox_add_cpu_aarch64_test(aarch64-write-read                 100 write-read.cc)
qbox_add_cpu_aarch64_test(aarch64-dmi-test-async-inval       100 dmi-test-async-inval.cc)
qbox_add_cpu_aarch64_test(halt-tests                         100 halt-tests.cc)
qbox_add_cpu_aarch64_test(reset-test-system                  100 reset-test-system.cc)
qbox_add_cpu_aarch64_test(reset-test-cpu                     100 reset-test-cpu.cc)
qbox_add_cpu_aarch64_test(aarch64-smmu-router-stress-test-v2 100 smmu-router-stress-test-v2.cc)
qbox_add_cpu_aarch64_test(aarch64-smmu500-secure-attrs        100 smmu500-secure-attrs.cc)

qbox_add_cpu_test_executable(aarch64-start-in-reset-release-test start-in-reset-release-test.cc)
qbox_build_firmware_bin(start-in-reset-release-test aarch64 "${CMAKE_CURRENT_SOURCE_DIR}")
qbox_attach_firmware(aarch64-start-in-reset-release-test start-in-reset-release-test)
if(TARGET aarch64-start-in-reset-release-test)
    add_test(
        NAME aarch64-start-in-reset-release-test
        COMMAND $<TARGET_FILE:aarch64-start-in-reset-release-test>
            -p test-bench.inst.managed_start_in_reset_release=true
            -p test-bench.inst.accel=tcg
            -p test-bench.inst.tcg_mode=MULTI
            -p test-bench.inst.sync_policy=multithread-quantum
            -p test-bench.inst.time_sync_strategy=quantum_keeper
            -p log_level=0
    )
    set_tests_properties(aarch64-start-in-reset-release-test PROPERTIES TIMEOUT 30)
    add_test(
        NAME aarch64-coroutine-start-in-reset-release-test
        COMMAND $<TARGET_FILE:aarch64-start-in-reset-release-test>
            -p test-bench.instance_reset_while_held=true
            -p test-bench.inst.managed_start_in_reset_release=true
            -p test-bench.inst.accel=tcg
            -p test-bench.inst.tcg_mode=COROUTINE
            -p test-bench.inst.sync_policy=tlm2
            -p test-bench.inst.icount=true
            -p test-bench.inst.icount_mips_shift=2
            -p test-bench.inst.coroutine_slice_ns=10000
            -p log_level=0
    )
    set_tests_properties(aarch64-coroutine-start-in-reset-release-test PROPERTIES TIMEOUT 30)
endif()

qbox_add_cpu_test_executable(
    aarch64-single-tcg-five-cpu-shutdown-test
    single-tcg-five-cpu-shutdown-test.cc)
qbox_build_firmware_bin(single-tcg-five-cpu-shutdown-test aarch64 "${CMAKE_CURRENT_SOURCE_DIR}")
qbox_attach_firmware(aarch64-single-tcg-five-cpu-shutdown-test single-tcg-five-cpu-shutdown-test)
if(TARGET aarch64-single-tcg-five-cpu-shutdown-test)
    add_test(
        NAME aarch64-single-tcg-five-cpu-shutdown-test
        COMMAND $<TARGET_FILE:aarch64-single-tcg-five-cpu-shutdown-test>
            -p test-bench.inst.accel=tcg
            -p test-bench.inst.tcg_mode=SINGLE
            -p test-bench.inst.sync_policy=multithread-quantum
            -p test-bench.inst.time_sync_strategy=quantum_keeper
            -p log_level=0
    )
    set_tests_properties(
        aarch64-single-tcg-five-cpu-shutdown-test
        PROPERTIES TIMEOUT 30)
endif()

qbox_add_cpu_test_executable(aarch64-managed-timer-wfi-test managed-timer-wfi-test.cc)
qbox_build_firmware_bin(managed-timer-wfi-test aarch64 "${CMAKE_CURRENT_SOURCE_DIR}")
qbox_attach_firmware(aarch64-managed-timer-wfi-test managed-timer-wfi-test)
if(TARGET aarch64-managed-timer-wfi-test)
    target_link_libraries(aarch64-managed-timer-wfi-test PRIVATE
        arm_gicv3 qemu_arm_arch_timer_mmio)
    foreach(test_case IN ITEMS baseline timer-wake)
        if(test_case STREQUAL "baseline")
            set(timer_ticks 0)
            set(expect_timer_wake false)
        else()
            set(timer_ticks 10000)
            set(expect_timer_wake true)
        endif()
        add_test(
            NAME aarch64-managed-timer-wfi-${test_case}
            COMMAND $<TARGET_FILE:aarch64-managed-timer-wfi-test>
                -p test-bench.inst.managed_start_in_reset_release=true
                -p test-bench.inst.accel=tcg
                -p test-bench.inst.tcg_mode=MULTI
                -p test-bench.inst.sync_policy=multithread-freerunning
                -p test-bench.inst.time_sync_strategy=quantum_keeper
                -p test-bench.gic.num_spi=64
                -p test-bench.gic.redist_region=[1]
                -p test-bench.timer.nr_frames=1
                -p test-bench.timer_ticks=${timer_ticks}
                -p test-bench.expect_timer_wake=${expect_timer_wake}
                -p log_level=0)
        set_tests_properties(aarch64-managed-timer-wfi-${test_case}
                             PROPERTIES TIMEOUT 30)
    endforeach()
endif()
if(UNIX)
    qbox_add_cpu_test_executable(aarch64-managed-uart-fifo-wfi-test
                                 managed-uart-fifo-wfi-test.cc)
    qbox_build_firmware_bin(managed-uart-fifo-wfi-test aarch64 "${CMAKE_CURRENT_SOURCE_DIR}")
    qbox_attach_firmware(aarch64-managed-uart-fifo-wfi-test managed-uart-fifo-wfi-test)
    if(TARGET aarch64-managed-uart-fifo-wfi-test)
        target_link_libraries(aarch64-managed-uart-fifo-wfi-test PRIVATE
            arm_gicv3 uart-pl011 char_backend_file)
        add_test(
            NAME aarch64-managed-uart-fifo-active
            COMMAND $<TARGET_FILE:aarch64-managed-uart-fifo-wfi-test>
                -p test-bench.inst.managed_start_in_reset_release=true
                -p test-bench.inst.accel=tcg
                -p test-bench.inst.tcg_mode=MULTI
                -p test-bench.inst.sync_policy=multithread-freerunning
                -p test-bench.inst.time_sync_strategy=quantum_keeper
                -p test-bench.gic.num_spi=64
                -p test-bench.gic.redist_region=[1]
                -p log_level=0)
        set_tests_properties(aarch64-managed-uart-fifo-active
                             PROPERTIES TIMEOUT 30)
        add_test(
            NAME aarch64-managed-uart-fifo-quiescent
            COMMAND $<TARGET_FILE:aarch64-managed-uart-fifo-wfi-test>
                -p test-bench.inst.managed_start_in_reset_release=true
                -p test-bench.inst.accel=tcg
                -p test-bench.inst.tcg_mode=MULTI
                -p test-bench.inst.sync_policy=multithread-freerunning
                -p test-bench.inst.time_sync_strategy=quantum_keeper
                -p test-bench.gic.num_spi=64
                -p test-bench.gic.redist_region=[1]
                --async-host-input-after-wfi
                -p log_level=0)
        set_tests_properties(aarch64-managed-uart-fifo-quiescent
                             PROPERTIES TIMEOUT 30)
        add_test(
            NAME aarch64-managed-uart-fifo-closed-writer
            COMMAND $<TARGET_FILE:aarch64-managed-uart-fifo-wfi-test>
                -p test-bench.inst.managed_start_in_reset_release=true
                -p test-bench.inst.accel=tcg
                -p test-bench.inst.tcg_mode=MULTI
                -p test-bench.inst.sync_policy=multithread-freerunning
                -p test-bench.inst.time_sync_strategy=quantum_keeper
                -p test-bench.gic.num_spi=64
                -p test-bench.gic.redist_region=[1]
                --closed-writer-after-wfi
                -p log_level=0)
        set_tests_properties(aarch64-managed-uart-fifo-closed-writer
                             PROPERTIES TIMEOUT 30)
        add_test(
            NAME aarch64-managed-uart-fifo-cancel-eintr
            COMMAND $<TARGET_FILE:aarch64-managed-uart-fifo-wfi-test>
                --cancel-eintr-self-test)
        set_tests_properties(aarch64-managed-uart-fifo-cancel-eintr
                             PROPERTIES TIMEOUT 30)
    endif()
endif()

# Cortex-M uses the aarch64 libqemu target, but executes Thumb firmware.
qbox_add_cpu_test_executable(mprofile-wait-test mprofile-wait-test.cc)
qbox_build_firmware_bin(mprofile-wait-test thumb "${CMAKE_CURRENT_SOURCE_DIR}")
qbox_attach_firmware(mprofile-wait-test mprofile-wait-test)
target_link_libraries(mprofile-wait-test PRIVATE cpu_arm_cortexM55)
foreach(tcg_mode IN ITEMS SINGLE MULTI)
    add_test(NAME mprofile-wait-${tcg_mode}
        COMMAND $<TARGET_FILE:mprofile-wait-test>
            -p test-bench.inst.managed_start_in_reset_release=true
            -p test-bench.inst.accel=tcg
            -p test-bench.inst.tcg_mode=${tcg_mode}
            -p test-bench.inst.sync_policy=multithread-freerunning
            -p test-bench.inst.time_sync_strategy=quantum_keeper
            -p log_level=0)
    set_tests_properties(mprofile-wait-${tcg_mode} PROPERTIES TIMEOUT 15)
endforeach()
