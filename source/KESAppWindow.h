//========================================================================================
//
//  KESAppWindow.h - InDesign's own window, as the DOM (2026-12-11):
//    app.kesWindowBounds          - [top, left, bottom, right] in screen pixels; set it to put the window there, NORMAL
//    app.kesWindowState           - KesWindowStateKind.KES_NORMAL / KES_MAXIMIZED / KES_MINIMIZED; set it as the title
//                                   bar's buttons do
//    app.kesRememberWindowPlace   - true to have the window come back at the next start where it was at the quit
//  The DOM has none of them: layoutWindow.bounds is a document's window, panel.kesScreenBounds a panel's. The window is the
//  UI half's (IKESUiReader::AppWindow / SetAppWindowBounds / SetAppWindowState, KESUIMainWindow - which also writes
//  the place at the quit and puts it back at the start); the switch is the application label KESAppWindowLabel.h keeps.
//  This file reads the request, checks what is given, and writes the answer. Not a change to a document: nothing to undo.
//
//========================================================================================

#pragma once
#ifndef __KESAppWindow_h__
#define __KESAppWindow_h__

#include "ScriptData.h"

#include <string>

class IScript;
class IScriptRequestData;

namespace KESAppWindow
{
	/** app.kesWindowBounds / kesWindowState / kesRememberWindowPlace, read and written. kInvalidParameterError for a value
		refused, kFailure for what could not be done - each with `why`. */
	ErrorCode Access(ScriptID propID, IScriptRequestData* data, IScript* script, std::string& why);
}

#endif // __KESAppWindow_h__

// End, KESAppWindow.h.
