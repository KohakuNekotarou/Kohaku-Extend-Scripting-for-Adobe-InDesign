//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES): what memory a Python script may take. Python runs inside InDesign, so a script
//  that asks for more than this PC can spare would take it from InDesign, which ends when it gets none. A large piece is refused
//  before that - the script reads MemoryError, and InDesign goes on.
//
//========================================================================================

#ifndef __KESPythonMemory_h__
#define __KESPythonMemory_h__

#include <windows.h>

namespace KESPythonMemory
{
	/** Puts the guard in front of the allocators of the CPython in dll, which goes on using its own behind it. Once, after the
		interpreter started. False when that DLL has not the functions for it: Python runs without the guard. */
	bool Guard(HMODULE dll);
}

#endif	// __KESPythonMemory_h__

// End, KESPythonMemory.h.
