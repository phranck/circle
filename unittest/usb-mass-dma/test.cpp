// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <cstdint>
#include <cstring>
#include <new>
#include <initializer_list>

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using uintptr = uintptr_t;
using boolean = bool;

#define TRUE true
#define FALSE false
#define PACKED __attribute__ ((packed))
#define DMA_BUFFER(type, name, size) alignas(64) type name[size]
#define IS_CACHE_ALIGNED(ptr, len) (((uintptr (ptr) | (len)) & 63) == 0)
// Stand in for the linker's section boundaries, including a gap between sections.
alignas(64) static u8 image[2560];
#define __data_start image[64]
#define __data_end image[640]
#define __bss_start image[768]
#define __bss_end image[1344]
#define MEM_KERNEL_END uintptr (image + 1920)
enum { HEAP_DMA30, DESCRIPTOR_ENDPOINT, REQUEST_TO_ENDPOINT, REQUEST_OUT, CLEAR_FEATURE,
       ENDPOINT_HALT, REQUEST_CLASS, REQUEST_TO_INTERFACE, LogError, LogDebug };
void *operator new[] (size_t size, int) { return ::operator new[] (size); }
static u16 le2be16 (u16 value) { return __builtin_bswap16 (value); }
static u32 le2be32 (u32 value) { return __builtin_bswap32 (value); }

struct CLogger {
	static CLogger *Get () { static CLogger logger; return &logger; }
	void Write (const char *, int, const char *, ...) {}
};
struct CTimer { static CTimer *Get () { static CTimer timer; return &timer; } void MsDelay (unsigned) {} };
struct CNumberPool {
	enum : unsigned { Invalid = ~0U };
	explicit CNumberPool (unsigned) {}
	unsigned AllocateNumber (bool) { return 1; }
	void FreeNumber (unsigned) {}
};
struct CString { void Format (const char *, unsigned) {} };
struct CDeviceNameService {
	static CDeviceNameService *Get () { static CDeviceNameService service; return &service; }
	void AddDevice (CString &, void *, bool) {}
	void RemoveDevice (const char *, unsigned, bool) {}
};
struct CPartitionManager {
	CPartitionManager (void *, CString &) {}
	bool Initialize () { return true; }
};
struct TUSBEndpointDescriptor { u8 bmAttributes, bEndpointAddress; };
struct CUSBEndpoint {
	CUSBEndpoint (void *, const TUSBEndpointDescriptor *) {}
	unsigned GetNumber () { return 1; }
	void ResetPID () {}
};
struct CUSBHostController {
	int Transfer (CUSBEndpoint *, void *, size_t);
	int ControlMessage (CUSBEndpoint *, int, int, int, int, void *, int) { return -1; }
	void *original;
	bool direct;
	bool reading;
	u32 tag {};
};
struct CUSBFunction {
	CUSBHostController *host;
	explicit CUSBFunction (CUSBHostController *controller) : host (controller) {}
	explicit CUSBFunction (CUSBFunction *function) : host (function->host) {}
	CUSBHostController *GetHost () { return host; }
	void *GetDevice () { return nullptr; }
	CUSBEndpoint *GetEndpoint0 () { return nullptr; }
	unsigned GetInterfaceNumber () { return 0; }
	unsigned GetNumEndpoints () { return 0; }
	void ConfigurationError (const char *) {}
	void *GetDescriptor (int) { return nullptr; }
	bool Configure () { return false; }
};

#include <usb/usbmassdevice.cpp>

int CUSBHostController::Transfer (CUSBEndpoint *, void *buffer, size_t size)
{
	if (size == sizeof (TCBW))
	{
		auto *command = static_cast<TCBW *> (buffer);
		tag = command->dCWBTag;
		reading = command->bmCBWFlags == CBWFLAGS_DATA_IN;
	}
	else if (size == sizeof (TCSW))
	{
		TCSW result {CSWSIGNATURE, tag, 0, CSWSTATUS_PASSED};
		memcpy (buffer, &result, size);
	}
	else
	{
		assert (size == UMSD_BLOCK_SIZE);
		assert ((buffer == original) == direct);
		if (reading)
			memset (buffer, 0x5a, size);
		else
			for (size_t i = 0; i < size; ++i)
				assert (static_cast<u8 *> (buffer)[i] == 0xa5);
	}
	return static_cast<int> (size);
}

int main ()
{
	CUSBHostController host {};
	CUSBFunction function (&host);
	CUSBBulkOnlyMassStorageDevice drive (&function);
	// Check both ends of .data and .bss, including aligned starts whose
	// transfers cross the end, gaps, and aligned and unaligned external buffers.
	for (unsigned offset : {0U, 64U, 65U, 128U, 192U, 640U, 768U, 769U, 832U, 896U, 1344U,
				1920U, 1984U, 1985U})
	{
		u8 *buffer = image + offset;
		host.original = buffer;
		host.direct = offset == 64 || offset == 128 || offset == 768
			   || offset == 832 || offset == 1984;
		memset (buffer, 0xa5, UMSD_BLOCK_SIZE);
		assert (drive.Write (buffer, UMSD_BLOCK_SIZE) == UMSD_BLOCK_SIZE);
		assert (drive.Read (buffer, UMSD_BLOCK_SIZE) == UMSD_BLOCK_SIZE);
		for (unsigned i = 0; i < UMSD_BLOCK_SIZE; ++i)
			assert (buffer[i] == 0x5a);
	}
}
