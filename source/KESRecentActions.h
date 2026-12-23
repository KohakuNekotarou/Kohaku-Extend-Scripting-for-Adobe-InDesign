//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the person's recent actions for scripts (2026-12-13): app.kesWatchActions,
//  app.kesRecentActions, app.kesRepeatAction([number]) and the event kesAfterRecentActionsChange on the application.
//
//  WHERE EACH PART LIVES: the recording is the UI half's (KESUIRepeat - it watches the actions; menus and actions are UI
//   work), asked through IKESUiReader (RecentActions, RepeatRecentAction, WatchActions). The switch's kept state is the
//   model half's (IKESRepeatControl - the application label kesWatchActions). This file is the scripting side: the
//   properties, the method and the event.
//  THE EVENT: the UI half says the list changed (IKESRepeatControl::RecentChanged -> Changed); a one-shot timer is booked
//   and the event is told at the top of the event loop only (KESCommandEvents::AtTheTop - no call of ours, dialog, menu,
//   drag, progress bar or running script), else looked at again 150 ms later - the click events' way (KESClickEvents.cpp).
//   However many changes come before it, one telling. A change made while a listener runs (kesRepeatAction called from it)
//   is told once more after it, at the next idle. A MutationEvent: attributeName kesRecentActions, attributeValue the list
//   as app.kesRecentActions reads it then.
//  Main thread only, all of it.
//
//========================================================================================

#ifndef __KESRecentActions_h__
#define __KESRecentActions_h__

#include "ScriptData.h"		// ScriptID

#include <string>

class IScript;
class IScriptRequestData;

namespace KESRecentActions
{
	/** The list changed (IKESRepeatControl::RecentChanged): the event booked for the next idle - only when the application has
		a listener for it, and not while quitting. */
	void Changed();

	/** app.kesWatchActions (read and written) and app.kesRecentActions (read). The caller refuses a write of the latter.
		@param why OUT when not kSuccess: the words a script is shown. */
	ErrorCode Access(ScriptID propID, IScriptRequestData* data, IScript* script, std::string& why);

	/** app.kesRepeatAction([number]) - true when it was done; false when it is off, the number is in no row now, or the row
		cannot be done now (never thrown for those: a key's script would show a warning each time). */
	ErrorCode Repeat(IScriptRequestData* data, IScript* script, std::string& why);

	/** The timer stopped and let go - before this DLL goes (the timer holds a function of it). */
	void Shutdown();
}

#endif // __KESRecentActions_h__

// End, KESRecentActions.h.
