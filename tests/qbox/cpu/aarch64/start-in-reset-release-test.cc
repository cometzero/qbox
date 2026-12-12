/*
 * This file is part of libqbox
 * Copyright (c) 2026 Qualcomm Innovation Center, Inc. All Rights Reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <array>
#include <atomic>
#include <cstdio>

#include <systemc>

#include "test/cpu.h"
#include "test/tester/mmio.h"

#include "cortex-a53.h"
#include "qemu-instance.h"

class CpuArmStartInResetReleaseTest : public CpuTestBenchBase
{
    static constexpr size_t CPU_COUNT = 4;
    static constexpr unsigned int RELEASE_ROUNDS = 8;

    QemuInstanceManager m_inst_manager;
    QemuInstance m_inst;
    sc_core::sc_vector<cpu_arm_cortexA53> m_cpus;
    CpuTesterMmio m_tester;
    global_peripheral_initiator m_gpi;
    sc_core::sc_vector<sc_core::sc_out<bool>> m_reset;
    sc_core::sc_out<bool> m_instance_reset;
    cci::cci_param<bool> p_instance_reset_while_held;
    std::atomic<bool> m_held{false};
    std::array<unsigned int, CPU_COUNT> m_writes{};
    gs::async_event m_keepalive;
    gs::async_event m_cpu_write;

public:
    CpuArmStartInResetReleaseTest(const sc_core::sc_module_name& n)
        : CpuTestBenchBase(n, qemu::Target::AARCH64)
        , m_inst_manager("inst_manager")
        , m_inst("inst", &m_inst_manager, qemu::Target::AARCH64)
        , m_cpus("cpu", CPU_COUNT,
                 [this](const char* name, size_t) {
                     return new cpu_arm_cortexA53(name, m_inst);
                 })
        , m_tester("tester", *this)
        , m_gpi("gpi", m_inst, m_cpus[0])
        , m_reset("reset", CPU_COUNT)
        , m_instance_reset("instance_reset")
        , p_instance_reset_while_held("instance_reset_while_held", false)
        , m_keepalive("keepalive")
        , m_cpu_write("cpu_write")
    {
        TEST_ASSERT(m_inst.manages_start_in_reset_release());
        m_keepalive.async_attach_suspending();

        for (size_t i = 0; i < m_cpus.size(); ++i) {
            auto& cpu = m_cpus[i];
            cpu.p_mp_affinity = i;
            cpu.p_has_el3 = false;
            cpu.p_has_el2 = false;
            cpu.p_start_powered_off = i != 0 &&
                !(p_instance_reset_while_held && i == CPU_COUNT - 1);
            cpu.p_start_in_reset = true;
            cpu.p_reset_power_on = true;
            m_reset[i].bind(cpu.reset);
            m_router.add_initiator(cpu.socket);
        }
        m_router.add_initiator(m_gpi.m_initiator);
        m_instance_reset.bind(m_inst.reset);

        load_firmware_binary<uint64_t>(FIRMWARE_BIN_PATH, MEM_ADDR,
                                       { CpuTesterMmio::MMIO_ADDR, m_inst.get_tcg_mode() == QemuInstance::TCG_COROUTINE });

        SC_THREAD(release_cpus);
        if (m_inst.get_tcg_mode() != QemuInstance::TCG_COROUTINE) {
            m_cpus[0].reset_cb(false);
        }
    }

    void release_cpus()
    {
        sc_core::sc_unsuspendable();
        wait(sc_core::SC_ZERO_TIME);

        const bool coroutine = m_inst.get_tcg_mode() == QemuInstance::TCG_COROUTINE;
        if (coroutine) {
            wait(10, sc_core::SC_MS);
            m_cpus[0].reset_cb(false);
        }
        wait(m_cpu_write);
        if (coroutine) {
            // A timed peripheral event must fire while the released CPU spins.
            const auto start = m_inst.get().get_virtual_clock();
            wait(1, sc_core::SC_US);
            const sc_core::sc_time elapsed(m_inst.get().get_virtual_clock() - start, sc_core::SC_NS);
            TEST_ASSERT(elapsed < sc_core::sc_time(1, sc_core::SC_MS));
            // A device can access the global I/O region on this same host thread.
            auto& qemu = m_inst.get();
            auto memory = qemu.get_system_memory();
            qemu.lock_iothread();
            const auto write = memory->dispatch_write(MEM_ADDR + 0x200, 0x76543210U, 4, {});
            uint64_t value = 0;
            const auto read = memory->dispatch_read(MEM_ADDR + 0x200, &value, 4, {});
            qemu.unlock_iothread();
            TEST_ASSERT(write == qemu::MemoryRegionOps::MemTxOK);
            TEST_ASSERT(read == qemu::MemoryRegionOps::MemTxOK);
            TEST_ASSERT(value == 0x76543210U);
        }
        std::fprintf(stderr, "RESET-TEST initial CPU0 write\n");
        TEST_ASSERT(m_writes[0] == 1);
        TEST_ASSERT(total_writes() == 1);

        for (size_t i = 1; i < m_reset.size(); ++i) {
            m_reset[i].write(false);
        }
        while (total_writes() != m_writes.size()) {
            wait(m_cpu_write);
        }
        for (size_t i = 1; i < m_writes.size(); ++i) {
            TEST_ASSERT(m_writes[i] == 1);
        }

        for (unsigned int round = 1; round < RELEASE_ROUNDS; ++round) {
            std::fprintf(stderr, "RESET-TEST round %u hold\n", round);
            const size_t held_count = p_instance_reset_while_held ? CPU_COUNT - 1 : CPU_COUNT;
            m_held = p_instance_reset_while_held;
            for (size_t i = 0; i < held_count; ++i) {
                m_reset[i].write(true);
            }
            wait(sc_core::SC_ZERO_TIME);
            if (p_instance_reset_while_held) {
                // The unheld last CPU proves that this asynchronous instance
                // reset actually completed; a timed sleep cannot prove that.
                m_instance_reset.write(true);
                m_instance_reset.write(false);
                while (m_writes.back() != round + 1) {
                    wait(m_cpu_write);
                }
                std::fprintf(stderr, "RESET-TEST round %u instance reset witnessed\n", round);
                for (size_t i = 0; i < held_count; ++i) {
                    TEST_ASSERT(m_writes[i] == round);
                }
                m_held = false;
            }
            for (size_t i = 0; i < held_count; ++i) {
                m_reset[i].write(false);
            }
            while (total_writes() != m_writes.size() * (round + 1)) {
                wait(m_cpu_write);
            }
            for (auto writes : m_writes) {
                TEST_ASSERT(writes == round + 1);
            }
            std::fprintf(stderr, "RESET-TEST round %u released\n", round);
        }

        m_keepalive.async_detach_suspending();
        sc_core::sc_stop();
        sc_core::sc_suspendable();
    }

    void map_irqs_to_cpus(sc_core::sc_vector<InitiatorSignalSocket<bool>>&) override {}

    void mmio_write(int, uint64_t addr, uint64_t data, size_t) override
    {
        const unsigned int cpuid = addr >> 3;

        TEST_ASSERT(cpuid < m_writes.size());
        TEST_ASSERT(!m_held.load() || cpuid == CPU_COUNT - 1);
        TEST_ASSERT(data == 1);
        TEST_ASSERT(m_writes[cpuid] < RELEASE_ROUNDS);
        ++m_writes[cpuid];
        m_cpu_write.async_notify();
    }

    uint64_t mmio_read(int, uint64_t offset, size_t size) override
    {
        TEST_ASSERT(m_inst.get_tcg_mode() == QemuInstance::TCG_COROUTINE);
        TEST_ASSERT(size == sizeof(uint64_t) && (offset == 0 || offset == 16));
        // Level 1 block descriptor, access flag set, inner-shareable, MAIR index 1.
        return (offset / sizeof(uint64_t) << 30) | 0x705;
    }

    bool dmi_request(int, uint64_t, size_t, tlm::tlm_dmi&) override
    {
        TEST_FAIL("Unexpected DMI request");
    }

private:
    unsigned int total_writes() const
    {
        unsigned int total = 0;
        for (auto writes : m_writes) {
            total += writes;
        }
        return total;
    }
};

int sc_main(int argc, char* argv[]) { return run_testbench<CpuArmStartInResetReleaseTest>(argc, argv); }
