//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - what a dialog of this process is, and whether one holds the user. See
//  KESModalsShared.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include <windows.h>

#include "KESModalsShared.h"
#include "KESCaller.h"		// IsOwnWindow - the title and the effects over InDesign are the caller's windows


namespace
{

const DWORD kClassMax = 64;

/** Finds a top-level window of this process to ask about. */
BOOL CALLBACK FindOwnTopLevel(HWND window, LPARAM param)
{
	DWORD pid = 0;
	::GetWindowThreadProcessId(window, &pid);
	if (pid != ::GetCurrentProcessId())
		return TRUE;
	if (!::IsWindowVisible(window))
		return TRUE;
	// NOT THE TITLE (KIDMCPTitle, 2026-10-29): it is owner-less and always on top, so this walk - which takes the first
	//  owner-less window from the top - would ask IT whether InDesign is hung or blocked, and its own thread always answers.
	if (KESCaller::IsOwnWindow(window))
		return TRUE;

	// THE FIRST VISIBLE ONE IS NOT GOOD ENOUGH: a dialog is visible too, and a dialog's window
	// belongs to the same thread, so either would do - but only a window with no owner is the
	// application's own. Taking the owner-less one keeps the reading about InDesign rather than
	// about whatever it happens to be showing.
	if (::GetWindow(window, GW_OWNER) != nil)
		return TRUE;

	*reinterpret_cast<HWND*>(param) = window;
	return FALSE;		// found one; stop
}

/** One more modal dialog of this process, by the two tests Count's walk makes (IsOurDialog, IsModalDialog) - without the
	text it reads, which DialogHoldsUser does not need and which a stalled thread can hold up. */
BOOL CALLBACK CountModal(HWND hwnd, LPARAM param)
{
	if (KESModals::IsOurDialog(hwnd, ::GetCurrentProcessId()) && KESModals::IsModalDialog(hwnd))
		++*reinterpret_cast<int32*>(param);
	return TRUE;
}

}	// anonymous namespace


/** Whether one window is a dialog of this process.

	THE ONE TEST, IN ONE PLACE. Counting, listing, capturing and dismissing all have to agree
	about what a dialog is, and they only can if they ask the same function.

	#32770 IS THE STANDARD DIALOG CLASS, AND EVERY INDESIGN MODAL MEASURED SO FAR IS ONE - alert
	boxes, the progress bar, a plug-in's own EVE dialog, the file browser. That is the useful part:
	this test does not care which mechanism raised the window, which is the whole advantage over
	intercepting alerts. If something ever turns up that is modal and is not one of these, this
	function is where it will have to be admitted.
*/
bool KESModals::IsOurDialog(HWND hwnd, DWORD ownPid)
{
	DWORD pid = 0;
	::GetWindowThreadProcessId(hwnd, &pid);
	if (pid != ownPid || !::IsWindowVisible(hwnd))
		return false;

	wchar_t cls[kClassMax] = { 0 };
	::GetClassNameW(hwnd, cls, kClassMax);
	if (::wcscmp(cls, L"#32770") != 0)
		return false;

	// NOTHING IS EXCLUDED HERE, ON PURPOSE (2026-08-28). This server's own progress bar was, for half a
	//  day, and that removed it from LISTING and ANSWERING as well as from the count - so its Cancel could
	//  be pressed only by a person. Listing and counting are separate questions; IsModalDialog answers the
	//  second. (The bar itself was removed on 2026-09-10.)
	return true;
}


/** Is THIS window a modal one - is it holding the user?

	MODALITY IS OBSERVABLE PER WINDOW, and this is the whole point: a modal dialog DISABLES ITS
	 OWNER, because that is how modality is implemented rather than a side effect of it. So the
	 owner's enabled state answers the question about this particular window, not about the
	 application in general.

	Measured 2026-08-28, both kinds on screen at once:

	    About box / keyboard shortcuts   owner disabled -> modal
	    a progress bar                   owner enabled  -> NOT modal

	A PROGRESS BAR IS NOT A MODAL DIALOG, AND CALLING IT ONE IS A DEFECT. It waits
	 for nobody, answers to nobody, and ends by itself. Counting it as a dialog someone is stuck
	 behind makes "1 dialog open" mean two different things on different days.

	Windows with no owner are treated as modal, because that is the shape of a dialog that owns
	 the application rather than the other way round, and saying "not modal" about something we
	 cannot judge would be the dangerous direction to be wrong in.
*/
bool KESModals::IsModalDialog(HWND hwnd)
{
	// ONE THAT IS ITSELF DISABLED TAKES NO ANSWER NOW (2026-12-26, measured): InDesign's progress bar under an alert owns the
	//  alert and is disabled by it, and its own owner is disabled too - so by the owner alone the bar read as a dialog waiting
	//  for a press, and a press was sent to it. What waits is the dialog over it.
	if (!::IsWindowEnabled(hwnd))
		return false;

	const HWND owner = ::GetWindow(hwnd, GW_OWNER);
	if (owner == nil)
		return true;

	return ::IsWindowEnabled(owner) == FALSE;
}


HWND KESModals::ApplicationWindow()
{
	HWND window = nil;
	::EnumWindows(FindOwnTopLevel, reinterpret_cast<LPARAM>(&window));
	return window;
}


bool16 KESModals::IsInputBlocked()
{
	// THE SAME WINDOW MainThreadIsHung ASKS ABOUT - the owner-less visible top-level one, which
	//  is the application rather than whatever it is showing. A dialog owns nothing and is owned,
	//  so this cannot accidentally read the dialog's own state.
	const HWND window = KESModals::ApplicationWindow();
	if (window == nil)
		return kFalse;		// nothing to judge by - say no rather than invent a yes

	// A MODAL DIALOG DISABLES ITS OWNER; THAT IS HOW MODALITY IS IMPLEMENTED, not a side effect.
	//  Measured 2026-08-28 with both kinds on screen: About box -> FALSE, progress bar -> TRUE.
	return ::IsWindowEnabled(window) ? kFalse : kTrue;
}


bool KESModals::DialogHoldsUser()
{
	if (KESModals::IsInputBlocked() != kFalse)
		return true;
	int32 modal = 0;
	::EnumWindows(CountModal, reinterpret_cast<LPARAM>(&modal));
	return modal > 0;
}
