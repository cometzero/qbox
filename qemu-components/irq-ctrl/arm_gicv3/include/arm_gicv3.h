/*
 * This file is part of libqbox
 * Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All Rights Reserved.
 * Author: GreenSocs 2020
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _LIBQBOX_COMPONENTS_IRQ_CTRL_ARM_GICV3_H
#define _LIBQBOX_COMPONENTS_IRQ_CTRL_ARM_GICV3_H

#include <sstream>
#include <stdexcept>

#include <systemc>
#include <cci_configuration>

#include <global_peripheral_initiator.h>
#include <libqemu-cxx/libqemu-cxx.h>

#include <device.h>
#include <cpu.h>
#include <ports/target.h>
#include <ports/qemu-initiator-signal-socket.h>
#include <ports/qemu-target-signal-socket.h>
#include <qemu-instance.h>
#include <module_factory_registery.h>

class arm_gicv3 : public QemuDevice
{
public:
    static const uint32_t NUM_PPI = 32;

protected:
    cci::cci_param<unsigned int> p_num_cpu;
    cci::cci_param<unsigned int> p_first_cpu_index;
    cci::cci_param<unsigned int> p_num_spi;
    cci::cci_param<unsigned int> p_num_espi;
    cci::cci_param<unsigned int> p_num_eppi;
    cci::cci_param<unsigned int> p_revision;
    cci::cci_param<std::vector<unsigned int> > p_redist_region;
    cci::cci_param<bool> p_has_security_extensions;
    cci::cci_param<bool> p_gic720ae;
    cci::cci_param<bool> p_has_multi_view;
    cci::cci_param<bool> p_has_lpi; // Locality specific Peripheral Interrupts
    cci::cci_param<bool> p_has_gicv4_1;
    cci::cci_param<bool> p_has_direct_lpi;
    cci::cci_param<bool> p_has_rvpeid;
    cci::cci_param<bool> p_has_vpend_valid_dirty;
    cci::cci_param<unsigned int> p_vpeid_bits;
public:
    TargetSignalSocket<uint64_t> internal_spi;
    QemuTargetSocket<> dist_iface;
    sc_core::sc_vector<QemuTargetSocket<> > redist_iface;

    /* Shared peripheral interrupts: sized with the p_num_spi parameter */
    sc_core::sc_vector<QemuTargetSignalSocket> spi_in;
    sc_core::sc_vector<QemuTargetSignalSocket> espi_in;

    /*
     * Private peripheral interrupts: 32 per CPUs, the outer vector is sized with the
     * number of CPUs.
     */
    sc_core::sc_vector<sc_core::sc_vector<QemuTargetSignalSocket> > ppi_in;

    sc_core::sc_vector<sc_core::sc_vector<QemuTargetSignalSocket> > eppi_in;

    /* Output interrupt lines. Vector are sized with the number of CPUs */
    sc_core::sc_vector<QemuInitiatorSignalSocket> irq_out;
    sc_core::sc_vector<QemuInitiatorSignalSocket> fiq_out;
    sc_core::sc_vector<QemuInitiatorSignalSocket> virq_out;
    sc_core::sc_vector<QemuInitiatorSignalSocket> vfiq_out;
    sc_core::sc_vector<QemuInitiatorSignalSocket> wake_request_out;

    bool runtime_set_spi(unsigned int index, bool value)
    {
        if (index < spi_in.size()) {
            spi_in[index]->write(value);
        } else if (index - spi_in.size() < espi_in.size()) {
            espi_in[index - spi_in.size()]->write(value);
        } else {
            return false;
        }
        return true;
    }

protected:
    unsigned count_owned_cpus(sc_core::sc_object* object) const
    {
        unsigned count = 0;
        auto* cpu = dynamic_cast<QemuCpu*>(object);
        if (cpu != nullptr && &cpu->get_qemu_inst() == &m_inst) {
            ++count;
        }
        for (auto* child : object->get_child_objects()) {
            count += count_owned_cpus(child);
        }
        return count;
    }

    void validate_cpu_ownership() const
    {
        unsigned owned_cpus = 0;
        for (auto* object : sc_core::sc_get_top_level_objects()) {
            owned_cpus += count_owned_cpus(object);
        }

        const unsigned required_cpus =
            p_first_cpu_index.get_value() + p_num_cpu.get_value();
        if (owned_cpus < required_cpus) {
            std::ostringstream message;
            message << name() << " realize error: QEMU instance "
                    << m_inst.name() << " owns " << owned_cpus
                    << " CPU(s), but GIC CPU index range ["
                    << p_first_cpu_index.get_value() << ", "
                    << (required_cpus - 1) << "] requires "
                    << required_cpus;
            throw std::runtime_error(message.str());
        }
    }

public:
    arm_gicv3(const sc_core::sc_module_name& name, sc_core::sc_object* o)
        : arm_gicv3(name, *(dynamic_cast<QemuInstance*>(o)))
    {
    }

    static const char* get_gicv3_type(QemuInstance& inst)
    {
        if (inst.is_kvm_enabled()) {
            return "kvm-arm-gicv3";
        } else if (inst.is_whpx_enabled()) {
            return "whpx-arm-gicv3";
        } else {
            return "arm-gicv3";
        }
    }

    arm_gicv3(const sc_core::sc_module_name& name, QemuInstance& inst, unsigned num_cpus = 0)
        : QemuDevice(name, inst, get_gicv3_type(inst))
        , p_num_cpu("num_cpus", num_cpus, "Number of CPU interfaces")
        , p_first_cpu_index("first_cpu_index", 0, "index of the first cpu attached to the GIC (default 0)")
        , p_num_spi("num_spi", 0, "Number of shared peripheral interrupts")
        , p_num_espi("num_espi", 0, "Number of extended shared peripheral interrupts")
        , p_num_eppi("num_eppi", 0, "Number of extended private peripheral interrupts per CPU")
        , p_revision("revision", 3, "Revision of the GIC (3 -> v3, 4 -> v4)")
        // , p_redist_region("redist_region", std::vector<unsigned int>({}),
        //                   "Redistributor regions configuration")
        , p_redist_region("redist_region",
                          std::vector<unsigned int>(gs::cci_get_vector<unsigned int>(
                              cci::cci_get_broker(), std::string(sc_module::name()) + ".redist_region")),
                          "Redistributor regions configuration")
        , p_has_security_extensions("has_security_extensions", false, "Enable security extensions")
        , p_gic720ae("gic720ae", false, "Enable the GIC-720AE model")
        , p_has_multi_view("has_multi_view", false, "Enable externally configured GIC-720AE view routing")
        , p_has_lpi("has_lpi", false, "Enable LPI")
        , p_has_gicv4_1("has_gicv4_1", false, "Expose GICv4.1 feature discovery")
        , p_has_direct_lpi("has_direct_lpi", false, "Expose GICv4.1 DirectLPI")
        , p_has_rvpeid("has_rvpeid", false, "Expose RVPEID support")
        , p_has_vpend_valid_dirty("has_vpend_valid_dirty", false, "Expose VPENDBASER Valid+Dirty support")
        , p_vpeid_bits("vpeid_bits", 16, "Number of VPEID bits")
        , internal_spi("internal_spi")
        , dist_iface("dist_iface", inst)
        , redist_iface("redist_iface", p_redist_region.get_value().size(),
                       [&inst](const char* n, int i) { return new QemuTargetSocket<>(n, inst); })
        , spi_in("spi_in", p_num_spi)
        , espi_in("espi_in", p_num_espi)
        , ppi_in("ppi_in_cpu", p_num_cpu,
                 [](const char* n, size_t i) { return new sc_core::sc_vector<QemuTargetSignalSocket>(n, NUM_PPI); })
        , eppi_in("eppi_in_cpu", p_num_cpu,
                  [this](const char* n, size_t) {
                      return new sc_core::sc_vector<QemuTargetSignalSocket>(n, p_num_eppi.get_value());
                  })
        , irq_out("irq_out", p_num_cpu)
        , fiq_out("fiq_out", p_num_cpu)
        , virq_out("virq_out", p_num_cpu)
        , vfiq_out("vfiq_out", p_num_cpu)
        , wake_request_out("wake_request_out", p_num_cpu)
    {
        internal_spi.register_value_changed_cb([this](const uint64_t& command) {
            runtime_set_spi(static_cast<uint32_t>(command), (command >> 32) & 1);
        });
    }

    void before_end_of_elaboration()
    {
        QemuDevice::before_end_of_elaboration();
        int i;

        m_dev.set_prop_int("num-cpu", p_num_cpu);
        m_dev.set_prop_int("first-cpu-index", p_first_cpu_index);
        m_dev.set_prop_int("num-irq", p_num_spi + NUM_PPI);
        m_dev.set_prop_int("revision", p_revision);

        bool irqchip_in_kernel = m_inst.is_kvm_enabled() || m_inst.is_whpx_enabled();
        if (p_num_espi.get_value() || p_num_eppi.get_value()) {
            if (irqchip_in_kernel) throw std::runtime_error("Extended GIC interrupts require TCG");
            m_dev.set_prop_int("num-espi", p_num_espi);
            m_dev.set_prop_int("num-eppi", p_num_eppi);
        }
        bool has_security_extensions = irqchip_in_kernel ? false : p_has_security_extensions.get_value();
        bool has_lpi = irqchip_in_kernel ? false : p_has_lpi.get_value();
        bool has_gicv4_1 = irqchip_in_kernel ? false : p_has_gicv4_1.get_value();
        bool has_direct_lpi = irqchip_in_kernel ? false : p_has_direct_lpi.get_value();
        bool has_rvpeid = irqchip_in_kernel ? false : p_has_rvpeid.get_value();
        bool has_vpend_valid_dirty = irqchip_in_kernel ? false : p_has_vpend_valid_dirty.get_value();
        m_dev.set_prop_bool("has-security-extensions", has_security_extensions);
        if (p_gic720ae.get_value()) {
            if (irqchip_in_kernel) throw std::runtime_error("GIC-720AE requires the TCG backend");
            m_dev.set_prop_bool("gic720ae", true);
        }
        if (p_has_multi_view.get_value()) {
            if (irqchip_in_kernel) throw std::runtime_error("GIC multi-view requires the TCG backend");
            m_dev.set_prop_bool("has-multi-view", true);
        }
        m_dev.set_prop_bool("has-lpi", has_lpi);
        m_dev.set_prop_bool("has-gicv4-1", has_gicv4_1);
        m_dev.set_prop_bool("has-direct-lpi", has_direct_lpi);
        m_dev.set_prop_bool("has-rvpeid", has_rvpeid);
        m_dev.set_prop_bool("has-vpend-valid-dirty", has_vpend_valid_dirty);
        m_dev.set_prop_int("vpeid-bits", p_vpeid_bits);
        if (has_lpi) {
            m_dev.set_prop_link("sysmem", *(this->get_qemu_inst().get().get_system_memory()));
        }
        m_dev.set_prop_uint_array("redist-region-count", p_redist_region.get_value());
    }

    void end_of_elaboration()
    {
        validate_cpu_ownership();
        QemuDevice::set_sysbus_as_parent_bus();
        QemuDevice::end_of_elaboration();

        qemu::SysBusDevice sbd(m_dev);
        int cpu, i;

        dist_iface.init(sbd, 0);

        for (i = 0; i < p_redist_region.get_value().size(); i++) {
            redist_iface[i].init(sbd, 1 + i);
        }

        /* SPIs in */
        for (i = 0; i < p_num_spi; i++) {
            spi_in[i].init(m_dev, i);
        }

        // Match gicv3_gpio_to_irq(): SPI, ESPI, all CPU PPIs, all CPU EPPIs.
        for (i = 0; i < p_num_espi; ++i) {
            espi_in[i].init(m_dev, p_num_spi + i);
        }
        const unsigned ppi_base = p_num_spi + p_num_espi;
        const unsigned eppi_base = ppi_base + p_num_cpu * NUM_PPI;
        for (cpu = 0; cpu < p_num_cpu; cpu++) {
            for (i = 0; i < NUM_PPI; i++) {
                ppi_in[cpu][i].init(m_dev, ppi_base + cpu * NUM_PPI + i);
            }
            for (i = 0; i < p_num_eppi; ++i) {
                eppi_in[cpu][i].init(m_dev, eppi_base + cpu * p_num_eppi + i);
            }
        }

        /* Output lines */
        for (cpu = 0; cpu < p_num_cpu; cpu++) {
            irq_out[cpu].init_sbd(sbd, p_num_cpu * 0 + cpu);
            fiq_out[cpu].init_sbd(sbd, p_num_cpu * 1 + cpu);
            virq_out[cpu].init_sbd(sbd, p_num_cpu * 2 + cpu);
            vfiq_out[cpu].init_sbd(sbd, p_num_cpu * 3 + cpu);
            if (!m_inst.is_kvm_enabled() && !m_inst.is_whpx_enabled()) {
                wake_request_out[cpu].init_sbd(sbd, p_num_cpu * 6 + cpu);
            }
        }

        if (m_inst.is_kvm_enabled() || m_inst.is_whpx_enabled()) {
            uint64_t val;
            qemu::MemoryRegionOps::MemTxAttrs attrs = {};
            sc_core::sc_object* init_obj = gs::find_sc_obj(nullptr, "platform.global_peripheral_initiator_arm_0");
            auto init = dynamic_cast<global_peripheral_initiator*>(init_obj);
            assert(init && "Failed to find global peripheral initiator");

            m_inst.get().lock_iothread();
            uint64_t addr;
            addr = gs::cci_get<uint64_t>(cci::cci_get_broker(), std::string(dist_iface.name()) + ".address");
            init->m_initiator.qemu_io_read(addr, &val, sizeof(val), attrs);
            for (i = 0; i < p_redist_region.get_value().size(); i++) {
                addr = gs::cci_get<uint64_t>(cci::cci_get_broker(), std::string(redist_iface[i].name()) + ".address");
                init->m_initiator.qemu_io_read(addr, &val, sizeof(val), attrs);
            }
            m_inst.get().unlock_iothread();
        }
    }
};

extern "C" void module_register();
#endif
