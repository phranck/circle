// SPDX-License-Identifier: GPL-3.0-or-later
#include <circle/types.h>
#include <circle/bcm2711.h>
#include <circle/bcm2711int.h>
#include <circle/memorymap64.h>
#include <circle/pci_regs.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifndef NDEBUG
extern "C" inline void assertion_failed (const char *expr, const char *, unsigned)
{
	printf ("assertion: %s\n", expr);
	abort ();
}
#endif

enum { MachineModelCM4, MachineModel4B, MachineModel400, MachineModelCM4S };
inline unsigned model, status, id, revision, writes, probes, notify, power, irq, disconnected;
inline unsigned slots, ports, version, context, header;
inline bool powered, reset, root;
inline uintptr base;
inline u64 dma;
constexpr uintptr internal = 0xfe9c0000;
constexpr uintptr external = 0x600000000UL;
constexpr u64 window = 0x400000000UL;
constexpr uintptr config = ARM_PCIE_HOST_BASE + 0x8000;
inline u32 read32 (uintptr addr)
{
	if (addr == ARM_PCIE_HOST_BASE + 0x4068) return status;
	if (addr == ARM_PCIE_HOST_BASE + PCI_CLASS_REVISION) return 0x06040000;
	if (addr == config + PCI_VENDOR_ID) { ++probes; return id; }
	if (addr == config + PCI_CLASS_REVISION) return revision;
	return 0;
}
inline u16 read16 (uintptr addr)
{
	if (addr == internal + 2 || addr == external + 2)
	{
		base = addr - 2;
		return version;
	}
	return 0;
}
inline u8 read8 (uintptr addr)
{
	if (addr == ARM_PCIE_HOST_BASE + PCI_HEADER_TYPE) return PCI_HEADER_TYPE_BRIDGE;
	if (addr == ARM_PCIE_HOST_BASE + 0xac) return PCI_CAP_ID_EXP;
	if (addr == config + PCI_HEADER_TYPE) return header;
	if (addr == config + PCI_INTERRUPT_PIN) return 1;
	return 0;
}
inline void write32 (uintptr addr, u32) { if (addr >= config && addr < config + 4096) ++writes; }
inline void write16 (uintptr addr, u16 v) { write32 (addr, v); }
inline void write8 (uintptr addr, u8 v) { write32 (addr, v); }
#define PCIE_BUS_NUM 1
#define PCIE_BUS_ONBOARD 0
#define PCIE_BUS_XHCI 0
struct TMemoryWindow { u64 CPUAddress, BusAddress, Size; };
struct CMachineInfo
{
	static CMachineInfo *Get () { static CMachineInfo m; return &m; }
	unsigned GetMachineModel () { return model; }
	TMemoryWindow GetPCIeMemory (unsigned) { return {external, 0, GIGABYTE}; }
	TMemoryWindow GetPCIeDMAMemory (unsigned) { return {0, window, GIGABYTE}; }
};
struct CInterruptSystem
{
	void ConnectIRQ (unsigned n, void (*) (void *), void *) { irq = n; }
	void DisconnectIRQ (unsigned n) { disconnected = n; }
};
struct CTimer { static void SimpleusDelay (unsigned) {} static void SimpleMsDelay (unsigned) {} };
enum { LogNotice, LogError, LogWarning, LogDebug };
struct CLogger
{
	static CLogger *Get () { static CLogger log; return &log; }
	void Write (const char *, int, const char *msg, ...) { puts (msg); }
};
enum { PROPTAG_NOTIFY_XHCI_RESET, PROPTAG_SET_POWER_STATE, DEVICE_ID_USB_HCD,
       POWER_STATE_ON = 1, POWER_STATE_WAIT = 2, POWER_STATE_NO_DEVICE = 2 };
struct TPropertyTagPowerState { unsigned nDeviceId, nState; };
struct TPropertyTagSimple { unsigned nValue; };
struct CBcmPropertyTags
{
	bool GetTag (unsigned, TPropertyTagSimple *, unsigned, unsigned) { ++notify; return true; }
	bool GetTag (unsigned, TPropertyTagPowerState *p, unsigned)
	{
		++power;
		p->nState = POWER_STATE_ON;
		return powered;
	}
};

#include <circle/usb/xhci.h>
#define INIT_PROTECTED_CLASS_ALLOCATOR(...)
#define USB_TIMEOUT_NONE 0
struct CUSBHostController
{
	CUSBHostController (bool) {}
	bool IsPlugAndPlay () { return true; }
};
struct CUSBRequest;
struct CXHCIEndpoint
{
	bool Transfer (CUSBRequest *, unsigned) { return false; }
	bool TransferAsync (CUSBRequest *, unsigned) { return false; }
	CXHCIEndpoint *GetXHCIEndpoint () { return this; }
};
struct CUSBRequest { CXHCIEndpoint *GetEndpoint () { return nullptr; } };
struct CXHCIUSBDevice
{
	TXHCIDeviceContext *GetDeviceContext () { return nullptr; }
	void TransferEvent (u8, u32, u8) {}
};
enum { COHERENT_SLOT_XHCI_START, COHERENT_SLOT_XHCI_END };
struct CMemorySystem { static uintptr GetCoherentPage (unsigned) { return 0; } };
struct CXHCISharedMemAllocator
{
	CXHCISharedMemAllocator (uintptr, uintptr) {}
	void *Allocate (size_t size, size_t, size_t)
	{
		static u64 pool[2048];
		static unsigned index;
		if (size == XHCI_PAGE_SIZE) index = 0;
		auto p = &pool[index];
		index += (size + 7) / 8;
		return p;
	}
	void Free (void *) {}
	unsigned GetFreeSpace () { return 0; }
};
struct CXHCIMMIOSpace
{
	CXHCIMMIOSpace (uintptr b) { base = b; }
	u32 cap_read32 (u32 off)
	{
		if (off == XHCI_REG_CAP_HCSPARAMS1) return (ports << 24) | slots;
		if (off == XHCI_REG_CAP_HCSPARAMS2) return 1 << 27;
		return context;
	}
	u32 op_read32 (u32 off) { return off == XHCI_REG_OP_PAGESIZE; }
	void op_write32 (u32 off, u32 v) { if (off == XHCI_REG_OP_CONFIG) slots = v; }
	void op_write64 (u32, u64 v) { dma = v; }
	bool op_wait32 (u32, u32, u32, unsigned) { return reset; }
	u32 rt_read32 (unsigned, u32) { return 0; }
	u64 rt_read64 (unsigned, u32) { return 0; }
	void rt_write32 (unsigned, u32, u32) {}
	void rt_write64 (unsigned, u32, u64) {}
	void DumpStatus () {}
};
class CXHCIDevice;
struct CXHCIEventManager
{
	CXHCIEventManager (CXHCIDevice *) {}
	bool IsValid () { return true; }
	TXHCITRB *HandleEvents () { return nullptr; }
	void DumpStatus () {}
};
using CXHCICommandManager = CXHCIEventManager;
struct CXHCIRootHub
{
	CXHCIRootHub (unsigned, CXHCIDevice *) {}
	bool Initialize () { return root; }
	void ReScanDevices () {}
	void DumpStatus () {}
	static void operator delete (void *) {}
	static void *operator new (size_t) { static char buf; return &buf; }
};
inline void debug_hexdump (void *, unsigned, const char *) {}
