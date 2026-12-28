//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - see KESPythonMemory.h.
//
//  CPython's own hooks (the C API's "Customize Memory Allocators"): PyMem_SetAllocator for the raw domain, which every piece over
//  512 bytes comes from, and PyObject_SetArenaAllocator for the blocks the small objects are cut from. Set after the interpreter
//  started, a hook has to go on to the allocator it found - it does.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESPythonMemory.h"

#include <psapi.h>

namespace
{
	// pymem.h's and objimpl.h's structures, as the stable documentation gives them.
	struct Allocator
	{
		void* ctx;
		void* (*malloc)(void* ctx, size_t size);
		void* (*calloc)(void* ctx, size_t count, size_t size);
		void* (*realloc)(void* ctx, void* ptr, size_t size);
		void (*free)(void* ctx, void* ptr);
	};
	struct ArenaAllocator
	{
		void* ctx;
		void* (*alloc)(void* ctx, size_t size);
		void (*free)(void* ctx, void* ptr, size_t size);
	};
	const int kRawDomain = 0;									// PYMEM_DOMAIN_RAW

	const size_t kAskedFrom = 64 * 1024;						// a smaller piece is not asked about
	const size_t kLarge = 16 * 1024 * 1024;
	const unsigned long long kLeftAfterLarge = 300ULL * 1024 * 1024;	// what has to stay for InDesign and the rest of the PC
	const unsigned long long kLeftAfterAny = 150ULL * 1024 * 1024;

	Allocator gRaw;
	ArenaAllocator gArena;

	/** Whether size bytes may still be taken. Any thread: raw pieces are asked for without the GIL.
		Commit alone does not say it: Windows lets the page file grow, and a piece larger than the memory this PC has free is then
		given - and written page by page through the disk, with InDesign's main thread and the whole PC waiting for it. So a large
		piece has to fit the memory that is free now with an eighth of the PC's beside it, and InDesign as a whole the PC's memory. */
	bool Spare(size_t size)
	{
		if (size < kAskedFrom)
			return true;
		MEMORYSTATUSEX m;
		m.dwLength = sizeof(m);
		if (!::GlobalMemoryStatusEx(&m))
			return true;
		if (m.ullAvailPageFile <= size || m.ullAvailPageFile - size < (size >= kLarge ? kLeftAfterLarge : kLeftAfterAny))
			return false;
		if (size >= kLarge && size > m.ullAvailPhys + m.ullTotalPhys / 8)
			return false;
		PROCESS_MEMORY_COUNTERS_EX used;
		used.cb = sizeof(used);
		return !::K32GetProcessMemoryInfo(::GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&used), sizeof(used))
			|| used.PrivateUsage + size <= m.ullTotalPhys;
	}

	void* RawMalloc(void*, size_t size)
	{
		return Spare(size) ? gRaw.malloc(gRaw.ctx, size) : nullptr;
	}

	void* RawCalloc(void*, size_t count, size_t size)
	{
		const bool fits = (size == 0 || count <= static_cast<size_t>(-1) / size);
		return (fits && Spare(count * size)) ? gRaw.calloc(gRaw.ctx, count, size) : nullptr;
	}

	void* RawRealloc(void*, void* ptr, size_t size)
	{
		return Spare(size) ? gRaw.realloc(gRaw.ctx, ptr, size) : nullptr;		// (the old piece stays the caller's)
	}

	void RawFree(void*, void* ptr)
	{
		gRaw.free(gRaw.ctx, ptr);
	}

	void* ArenaAlloc(void*, size_t size)
	{
		return Spare(size) ? gArena.alloc(gArena.ctx, size) : nullptr;
	}

	void ArenaFree(void*, void* ptr, size_t size)
	{
		gArena.free(gArena.ctx, ptr, size);
	}
}


bool KESPythonMemory::Guard(HMODULE dll)
{
	typedef void (*GetAllocator)(int, Allocator*);
	typedef void (*SetAllocator)(int, Allocator*);
	typedef void (*GetArena)(ArenaAllocator*);
	typedef void (*SetArena)(ArenaAllocator*);
	const GetAllocator get = reinterpret_cast<GetAllocator>(::GetProcAddress(dll, "PyMem_GetAllocator"));
	const SetAllocator set = reinterpret_cast<SetAllocator>(::GetProcAddress(dll, "PyMem_SetAllocator"));
	const GetArena getArena = reinterpret_cast<GetArena>(::GetProcAddress(dll, "PyObject_GetArenaAllocator"));
	const SetArena setArena = reinterpret_cast<SetArena>(::GetProcAddress(dll, "PyObject_SetArenaAllocator"));
	if (get == nullptr || set == nullptr || getArena == nullptr || setArena == nullptr)
		return false;
	get(kRawDomain, &gRaw);
	getArena(&gArena);
	Allocator raw = { nullptr, RawMalloc, RawCalloc, RawRealloc, RawFree };
	ArenaAllocator arena = { nullptr, ArenaAlloc, ArenaFree };
	set(kRawDomain, &raw);
	setArena(&arena);
	return true;
}

// End, KESPythonMemory.cpp.
