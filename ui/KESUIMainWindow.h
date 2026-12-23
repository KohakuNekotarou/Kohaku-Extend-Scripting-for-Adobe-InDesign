//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KESUI) - KESUIMainWindow.h: InDesign's own window (2026-12-11), for IKESUiReader's
//  AppWindow / SetAppWindowBounds / SetAppWindowState - see KESUIMainWindow.cpp.
//
//========================================================================================

#pragma once
#ifndef __KESUIMainWindow_h__
#define __KESUIMainWindow_h__

#include <string>

namespace KESUIMainWindow
{
	/** The window's box in screen pixels and its state (kKESWindowNormal / Maximized / Minimized); minimized, the box it
		comes back to. @return false with `why` when InDesign's main window is not found. */
	bool Read(int32& left, int32& top, int32& right, int32& bottom, int32& state, std::string& why);

	/** The window put at a box in screen pixels, NORMAL - restored first from maximized or minimized. A box smaller or larger
		than the window may be is refused with nothing moved; a placing that does not take puts the window back as it was, and
		the answer is false with `why`. */
	bool SetBounds(int32 left, int32 top, int32 right, int32 bottom, std::string& why);

	/** The window maximized, minimized or restored (state as Read gives it). */
	bool SetState(int32 state, std::string& why);
}

#endif // __KESUIMainWindow_h__

// End, KESUIMainWindow.h.
