//========================================================================================
//
//  KESDispatch.cpp
//
//  See KESDispatch.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IScript.h"
#include "IScriptMutationData.h"	// InitMutationEventCallback - the event is InDesign's own MutationEvent
#include "IScriptUtils.h"			// QueryApplicationScript

#include "CmdUtils.h"				// ProcessScheduledCmds
#include "ErrorUtils.h"				// GlobalErrorStatePreserver
#include "Utils.h"

#include "KESDispatch.h"


KESDispatch::Pass::Pass(const char* what, bool& telling) : fScope(what), fTelling(telling)
{
	fTelling = true;
}

KESDispatch::Pass::~Pass()
{
	fTelling = false;		// before fScope ends: the caller is told of the end with the watcher at rest
}


IScriptEventTarget* KESDispatch::QueryApplicationTarget()
{
	Utils<IScriptUtils> utils;
	InterfacePtr<IScript> application(utils.Exists() ? utils->QueryApplicationScript() : nil);
	InterfacePtr<IScriptEventTarget> target(application, UseDefaultIID());
	return target.forget();
}

bool KESDispatch::Listened(const IScriptEventTarget* target, const char* name, bool ancestors)
{
	if (target == nil)
		return false;
	PMString type(name);
	type.SetTranslatable(kFalse);
	return target->WillTriggerEventListeners(type, ancestors ? kTrue : kFalse) != kFalse;
}

void KESDispatch::Tell(IScriptEventTarget* target, ScriptElementID event, ScriptID property)
{
	GlobalErrorStatePreserver keepErrorState;
	target->DispatchScriptEvent(event, &IScriptMutationData::InitMutationEventCallback, &property);
}

void KESDispatch::Settle()
{
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
		return;
	CmdUtils::ProcessScheduledCmds();
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
}
