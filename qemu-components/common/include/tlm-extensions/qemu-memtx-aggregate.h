/*
 * This file is part of libqbox
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _LIBQBOX_TLM_EXTENSIONS_QEMU_MEMTX_AGGREGATE_H
#define _LIBQBOX_TLM_EXTENSIONS_QEMU_MEMTX_AGGREGATE_H

#include <tlm>
#include <tlm-extensions/qemu-memtx-attrs.h>

#include <libqemu-cxx/libqemu-cxx.h>

class QemuMemTxAttrsTlmExtension : public tlm::tlm_extension<QemuMemTxAttrsTlmExtension>
{
private:
    qemu::MemoryRegionOps::MemTxAttrs m_attrs;

public:
    QemuMemTxAttrsTlmExtension() = default;
    QemuMemTxAttrsTlmExtension(const QemuMemTxAttrsTlmExtension&) = default;
    explicit QemuMemTxAttrsTlmExtension(const qemu::MemoryRegionOps::MemTxAttrs& attrs): m_attrs(attrs) {}

    virtual tlm_extension_base* clone() const override { return new QemuMemTxAttrsTlmExtension(*this); }

    virtual void copy_from(tlm_extension_base const& ext) override
    {
        m_attrs = static_cast<const QemuMemTxAttrsTlmExtension&>(ext).m_attrs;
    }

    void set_attrs(const qemu::MemoryRegionOps::MemTxAttrs& attrs) { m_attrs = attrs; }
    qemu::MemoryRegionOps::MemTxAttrs get_attrs() const { return m_attrs; }
};

inline qemu::MemoryRegionOps::MemTxAttrs qemu_memtx_attrs_from_tlm(const tlm::tlm_generic_payload& trans)
{
    qemu::MemoryRegionOps::MemTxAttrs attrs;
    if (const auto* ext = trans.get_extension<QemuMemTxAttrsTlmExtension>()) attrs = ext->get_attrs();
    if (const auto* ext = trans.get_extension<gs::QemuMemTxSecureTlmExtension>()) attrs.secure = ext->value;
    if (const auto* ext = trans.get_extension<gs::QemuMemTxSpaceTlmExtension>()) {
        attrs.space = static_cast<uint8_t>(ext->value);
    }
    if (const auto* ext = trans.get_extension<gs::QemuMemTxUserTlmExtension>()) attrs.user = ext->value;
    if (const auto* ext = trans.get_extension<gs::QemuMemTxMemoryTlmExtension>()) attrs.memory = ext->value;
    if (const auto* ext = trans.get_extension<gs::QemuMemTxDebugTlmExtension>()) attrs.debug = ext->value;
    if (const auto* ext = trans.get_extension<gs::QemuMemTxRequesterIdTlmExtension>()) {
        attrs.requester_id = ext->value;
    }
    if (const auto* ext = trans.get_extension<gs::QemuMemTxPidTlmExtension>()) attrs.pid = ext->value;
    if (const auto* ext = trans.get_extension<gs::QemuMemTxAddressTypeTlmExtension>()) {
        attrs.address_type = ext->value;
    }
    if (const auto* ext = trans.get_extension<gs::QemuMemTxUnspecifiedTlmExtension>()) {
        attrs.unspecified = ext->value;
    }
    return attrs;
}

#endif
