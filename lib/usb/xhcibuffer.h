// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef _usb_xhcibuffer_h
#define _usb_xhcibuffer_h

#include <circle/memorymap.h>
#include <circle/synchronize.h>
#include <circle/types.h>

// Stack and heap follow the kernel reservation. Within it, only allow
// cache-aligned buffers wholly inside writable static storage (circle.ld).
// The transfer may be shorter than its padded DMA_BUFFER allocation.
static inline boolean IsXHCIBuffer (const void *pBuffer, size_t nLength)
{
	const uintptr nStart = (uintptr) pBuffer;
	if (nStart > MEM_KERNEL_END)
	{
		return TRUE;
	}

	return    IS_CACHE_ALIGNED (pBuffer, 0)
	       && (   (   nStart >= (uintptr) &__data_start
		       && nStart < (uintptr) &__data_end
		       && nLength <= (uintptr) &__data_end - nStart)
		   || (   nStart >= (uintptr) &__bss_start
		       && nStart < (uintptr) &__bss_end
		       && nLength <= (uintptr) &__bss_end - nStart));
}

#endif
