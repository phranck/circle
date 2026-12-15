// SPDX-License-Identifier: GPL-3.0-or-later
#include <circle/usb/xhcidevice.h>

static int failures;
#define CHECK(expr) do { if (!(expr)) { printf ("FAIL %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static void Setup (bool onboard)
{
	model = MachineModelCM4;
	status = onboard ? 0x80 : 0xb0;
	id = 0x34831106;
	revision = 0x0c033000;
	header = writes = probes = notify = power = irq = disconnected = 0;
	base = dma = 0;
	version = onboard ? 0x110 : 0x100;
	ports = onboard ? 1 : 5;
	slots = 64;
	context = onboard ? 4 : 0;
	powered = reset = root = true;
}

static bool Start ()
{
	CInterruptSystem interrupts;
	CTimer timer;
	CXHCIDevice device (&interrupts, &timer);
	return device.Initialize ();
}

static void Context (unsigned stride)
{
#ifdef XHCI_AUTO_SELECT
	TXHCIInputContext input;
	TXHCIDeviceContext output;
	memset (&output, 0x55, sizeof output);
	input.CopyDevice (&output);
	u8 *bytes = (u8 *) &input;
	CHECK ((u8 *) &input.GetSlot () == bytes + stride);
	CHECK (bytes[stride-1] == 0 && bytes[stride] == 0x55);
	CHECK (bytes[33*stride-1] == 0x55);
	for (unsigned ep = 1; ep <= 31; ++ep)
	{
		CHECK ((u8 *) input.GetEndpoint (ep) == bytes + (1+ep)*stride);
	}
	CHECK (XHCI_IS_SLOTID (stride) && !XHCI_IS_SLOTID (stride+1));
	CHECK (XHCI_CONFIG_MAX_REQUESTS == 8*stride);
	CHECK (XHCI_CONFIG_MAX_PORTS == (stride == 64 ? 1U : 5U));
#endif
}

int main ()
{
	Setup (true);
	CHECK (Start ());
	CHECK (base == internal && power == 1 && !probes && !notify && !writes);
	CHECK (irq == 208 && disconnected == irq && slots == 64);
	CHECK (XHCI_TO_DMA (0x1234) == 0x1234);
	Context (64);

	Setup (true);
	status = 0xb0;
	id = 0x12348086;
	revision = 0x01080200;
	CHECK (Start ());
	CHECK (base == internal && probes && !writes && !notify);

	for (unsigned board = MachineModelCM4; board <= MachineModel400; ++board)
	{
		Setup (false);
		model = board;
		CHECK (Start ());
		CHECK (base == external && writes && notify == 1 && !power);
		CHECK (irq == 175 && disconnected == irq && slots == 32);
		CHECK (XHCI_TO_DMA (0x1234) == (window | 0x1234));
		Context (32);
	}
	Setup (false);
	reset = false;
	CHECK (!Start () && !power && notify == 1);
	Setup (true);
	model = MachineModel4B;
	CHECK (!Start () && !power);
	Setup (true);
	status = 0x90;	// PHY up, data link down
	CHECK (!Start () && !power && !notify && !probes);
	Setup (true);
	status = 0x30;	// endpoint mode
	CHECK (!Start () && !power && !notify && !probes);
	Setup (false);
	id = 0xffffffff;
	CHECK (!Start () && !power && !notify && !writes);
	Setup (false);
	header = 1;
	CHECK (!Start () && !power && !notify && !writes);
	Setup (false);
	revision = 0x01080200;
	CHECK (!Start () && !power && !notify && !writes);
	Setup (true);
	status = 0xb0;
	id = 0x12348086;	// another xHCI controller
	CHECK (Start () && power && !notify && !writes);
	Setup (true);
	powered = false;
	CHECK (!Start () && !base);
	Setup (true);
	ports = 2;
	CHECK (!Start () && !irq);
	Setup (false);
	slots = 31;
	CHECK (!Start () && !irq && !power);
	Setup (false);
	context = 4;
	CHECK (!Start () && !irq && !power);
	Setup (false);
	version = 0;
	CHECK (!Start () && !power);
	Setup (false);
	root = false;
	CHECK (!Start () && !power && irq == disconnected);
	return failures != 0;
}
