//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - what a dialog of this process is, and whether one holds the user: the part of
//  KESModals that both sides ask. The scripting side lists and answers no dialog, but the events it dispatches wait while
//  a dialog holds the user (KESCommandEvents' AtTheTop). The listing and the answering are the MCP side's (KIDMCPModals.h,
//  which includes this file).
//
//  Win32 only, any thread: nothing of InDesign's is asked.
//
//========================================================================================

#ifndef __KESModalsShared_h__
#define __KESModalsShared_h__

#include <windows.h>

#include "KESDoor.h"			// KES_API

namespace KESModals
{
	/** Is user input actually being held by something? THIS, NOT A WINDOW COUNT, IS WHAT
		"STUCK" MEANS.

		Counting windows asks what SHAPE something has; this asks what it is DOING. The two come
		apart exactly where it matters, and it was measured on 2026-08-28 with both on screen:

		    a real modal (an About box)      main window IsWindowEnabled = FALSE
		    a progress bar                   main window IsWindowEnabled = TRUE

		Both are class #32770, so nothing about the window itself tells them apart - but only one
		is waiting for a person. The SDK says the same thing in words: IDialog.h calls a modal one
		that "stops all user action until dismissed", and a disabled main window is that sentence
		as something a program can read.

		A PROGRESS BAR IS NOT A DIALOG WE ARE STUCK BEHIND (user's observation, and the reason
		 this exists): it is not waiting for an answer, nobody has to do anything, and it will end
		 on its own. Treating it as a blockage abandons work that was progressing normally.

		Win32 for now, and DELIBERATELY SO: it must answer while the main thread is inside a
		 modal loop, and every SDK route needs that thread. IDialogMgr::IsModalDialogOpen() says
		 the same thing portably and would be the Mac answer, but it is a UI-plug-in interface and
		 it cannot be asked at the one moment the question matters. If this is ever ported, this
		 function is the whole surface to port.
		@return kTrue when the application's own top-level window is disabled.
	*/
	KES_API bool16 IsInputBlocked();

	/** (2026-10-28) Does a dialog hold the user now: the application window disabled (IsInputBlocked) - or a modal dialog
		standing that disabled another window of ours instead (Count, which asks each dialog about its own owner). WHY
		BOTH: an alert() raised while InDesign is not in front is owned by a hidden window and leaves the application window
		ENABLED (measured 2026-10-12, KIDMCPCrossing's Wait). On 2026-10-28 the crossing's Drain, asking IsInputBlocked
		alone, took such an alert for a progress bar's loop and kept a call that may change a document waiting behind it for
		the whole 50 s - where it was meant to be refused at once ("answer the dialog first") - and HandleToolsCall's
		refusal named the wrong one of its two reasons. A progress bar still answers false: it holds nobody. Win32, any
		thread. */
	KES_API bool DialogHoldsUser();

	/** Whether one window is a dialog of this process - visible, ours, the standard dialog class (#32770). THE one test:
		counting, listing, capturing and dismissing all ask it. */
	KES_API bool IsOurDialog(HWND hwnd, DWORD ownPid);

	/** Whether this dialog holds the user: its owner disabled - which is how a modal dialog is made - or it has none - and it
		is not disabled itself: then another dialog stands over it, and that one waits for the answer. A progress bar leaves
		its owner enabled and holds nobody. */
	KES_API bool IsModalDialog(HWND hwnd);

	/** The application's own window - the visible top-level window of this process with no owner, not the title or the
		effects drawn over InDesign - or nil. What MainThreadIsHung and IsInputBlocked ask about. Any thread. */
	KES_API HWND ApplicationWindow();
}

#endif // __KESModalsShared_h__

// End, KESModalsShared.h.
