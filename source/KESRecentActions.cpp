//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the person's recent actions for scripts (2026-12-13). See KESRecentActions.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "ICallbackTimer.h"			// the dispatch at the next idle (memory icallbacktimer)
#include "IIdleTask.h"				// kEndOfTime - what a one-shot callback MUST return
#include "IScript.h"
#include "IScriptEventTarget.h"
#include "IScriptRequestData.h"
#include "ISession.h"

// General includes:
#include "CreateObject.h"			// ::CreateObject - the timer
#include "ScriptData.h"
#include "ScriptingID.h"			// kInvalidParameterError
#include "ShuksanID.h"				// kCallbackTimerBoss, IID_ICALLBACKTIMER
#include <string>
#include <vector>

// Project includes:
#include "IKESRepeatControl.h"	// IsOn - the switch's kept state
#include "IKESUiReader.h"		// RecentActions / RepeatRecentAction / WatchActions - the recording is the UI half's
#include "KESCommandEvents.h"	// AtTheTop / Quitting - the command event's, shared
#include "KESDispatch.h"
#include "KESID.h"
#include "KESRecentActions.h"
#include "KESScriptingDefs.h"

namespace
{
bool				gWanted = false;		///< a change waits to be told
bool				gDispatching = false;	///< a listener of the event may be running
ICallbackTimer*		gTimer = nil;
const uint32		kLaterMs = 150;			///< not at the top yet: looked at again this much later

const char* const	kEventName = "kesAfterRecentActionsChange";	///< what addEventListener takes

bool Listened()
{
	InterfacePtr<IScriptEventTarget> target(KESDispatch::QueryApplicationTarget());
	return KESDispatch::Listened(target, kEventName, false);
}

ScriptData Words(const std::string& utf8)
{
	PMString words;
	words.SetUTF8String(utf8);
	words.SetTranslatable(kFalse);
	ScriptData out;
	out.SetPMString(words);
	return out;
}

void Book(uint32 msecs);

void Dispatch()
{
	if (!gWanted)
		return;
	gWanted = false;
	InterfacePtr<IScriptEventTarget> target(KESDispatch::QueryApplicationTarget());
	// Nobody listening any more (taken off since the change): nothing told.
	if (!KESDispatch::Listened(target, kEventName, false))
		return;
	KESDispatch::Pass pass("a kesAfterRecentActionsChange listener", gDispatching);
	KESDispatch::Tell(target, kKESAfterRecentActionsChangeEventScriptElement, p_KESRecentActions);
	KESDispatch::Settle();
	// A change the listener made (kesRepeatAction called from it) is told once more, at the next idle.
	if (gWanted)
		Book(0);
}

/** MUST RETURN kEndOfTime (a one-shot - memory icallbacktimer). */
uint32 Fired(void* /*refPtr*/)
{
	ICallbackTimer* const fired = gTimer;
	gTimer = nil;
	if (fired != nil)
		fired->Release();
	try
	{
		if (KESCommandEvents::Quitting())
		{
			gWanted = false;
			return IIdleTask::kEndOfTime;
		}
		if (gDispatching || !KESCommandEvents::AtTheTop())
		{
			Book(kLaterMs);
			return IIdleTask::kEndOfTime;
		}
		Dispatch();
	}
	catch (...)
	{
		// An exception out of here would travel up through InDesign's idle tasks.
	}
	return IIdleTask::kEndOfTime;
}

void Book(uint32 msecs)
{
	if (gTimer != nil)
		return;
	gTimer = (ICallbackTimer*)::CreateObject(kCallbackTimerBoss, IID_ICALLBACKTIMER);
	if (gTimer != nil)
		gTimer->StartTimer(Fired, msecs, nil);	// 0 = the very next idle
}

/** The UI half's reader on the session; nil without it (InDesign without its user interface, or KohakuMCPforInDesignUI not loaded). */
IKESUiReader* QueryUi()
{
	InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
	return ui.forget();
}

bool WatchIsOn()
{
	InterfacePtr<IKESRepeatControl> control((IKESRepeatControl*)::CreateObject(kKESRepeatControlBoss,
		IKESRepeatControl::kDefaultIID));
	return control != nil && control->IsOn() != kFalse;
}

/** app.kesRecentActions: [name, kind, enabled, shortcut, number] each, newest first; empty while off or without the UI half. */
ScriptData RecentList()
{
	ScriptListData list;
	InterfacePtr<IKESUiReader> ui(QueryUi());
	std::vector<KESRecentAction> rows;
	if (ui != nil)
		ui->RecentActions(rows);
	for (size_t i = 0; i < rows.size(); ++i)
	{
		ScriptListData row;
		row.push_back(Words(rows[i].fName));
		row.push_back(Words(rows[i].fKind));
		ScriptData enabled;
		enabled.SetBoolean(rows[i].fEnabled ? kTrue : kFalse);
		row.push_back(enabled);
		row.push_back(Words(rows[i].fShortcut));
		ScriptData number;
		number.SetInt32(rows[i].fNumber);
		row.push_back(number);
		list.push_back(ScriptData(row));
	}
	return ScriptData(list);
}
}	// anonymous namespace


void KESRecentActions::Changed()
{
	if (KESCommandEvents::Quitting())
		return;
	if (!gDispatching && !Listened())
		return;		// nobody listening: no timer (a listener added later reads the list as it is)
	gWanted = true;
	if (!gDispatching)
		Book(0);
}

ErrorCode KESRecentActions::Access(ScriptID propID, IScriptRequestData* data, IScript* script, std::string& why)
{
	if (propID.Get() == p_KESRecentActions)
	{
		if (!data->IsPropertyGet())
			return kFailure;
		data->AppendReturnData(script, propID, RecentList());
		return kSuccess;
	}

	// app.kesWatchActions
	if (data->IsPropertyGet())
	{
		ScriptData out;
		out.SetBoolean(WatchIsOn() ? kTrue : kFalse);
		data->AppendReturnData(script, propID, out);
		return kSuccess;
	}
	ScriptData value;
	bool16 on = kFalse;
	if (data->ExtractRequestData(propID, value) != kSuccess || value.GetBoolean(&on) != kSuccess)
	{
		why = "give true to have the person's actions recorded (app.kesRecentActions), false to stop and forget them";
		return kInvalidParameterError;
	}
	InterfacePtr<IKESUiReader> ui(QueryUi());
	if (ui == nil)
	{
		why = "the person's actions are heard by the user-interface half of Kohaku Extend Scripting for Adobe InDesign (KohakuExtendScriptingUI), and it is not here";
		return kFailure;
	}
	return ui->WatchActions(on != kFalse, why) ? kSuccess : kFailure;
}

ErrorCode KESRecentActions::Repeat(IScriptRequestData* data, IScript* script, std::string& why)
{
	int32 number = 0;		// left out: the newest
	ScriptData given;
	if (data->ExtractRequestData(p_KESNoteNumber, given) == kSuccess && given.GetType() != ScriptData::s_empty)
	{
		PMReal real = 0;
		const bool whole = (given.GetInt32(&number) == kSuccess)
			|| (given.GetPMReal(&real) == kSuccess && real == ::Round(real) && real > -2.0e9 && real < 2.0e9
				&& (number = ::ToInt32(real), true));
		if (!whole)
		{
			why = "give the number a row of app.kesRecentActions ends with, or leave it out for the newest";
			return kInvalidParameterError;
		}
	}
	bool done = false;
	InterfacePtr<IKESUiReader> ui(QueryUi());
	if (ui != nil && number >= 0)
	{
		std::string notDone;		// why it was not done - a false, not an error
		done = ui->RepeatRecentAction(number, notDone);
	}
	ScriptData out;
	out.SetBoolean(done ? kTrue : kFalse);
	data->AppendReturnData(script, ScriptID(e_KESRepeatAction), out);
	return kSuccess;
}

void KESRecentActions::Shutdown()
{
	if (gTimer != nil)
	{
		gTimer->StopTimer();
		gTimer->Release();
		gTimer = nil;
	}
	gWanted = false;
	gDispatching = false;
}

// End, KESRecentActions.cpp.
