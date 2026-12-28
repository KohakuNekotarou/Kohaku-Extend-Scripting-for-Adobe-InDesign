//========================================================================================
//
//  KESCaller.cpp
//
//  See KESCaller.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "KESCaller.h"
#include "KESHost.h"


namespace
{

int			gDispatchDepth = 0;			///< DispatchScopes standing - main thread only
const char*	gDispatching = nil;			///< the innermost one's words

/** The host's part, or nullptr with no host. */
IKESCaller* Caller()
{
	IKESHost* const host = KESHost::Get();
	return (host != nullptr) ? &host->Caller() : nullptr;
}

IKESCommandListener* Commands()
{
	IKESHost* const host = KESHost::Get();
	return (host != nullptr) ? &host->Commands() : nullptr;
}

}	// anonymous namespace


int KESCaller::CallsOnMainThread()
{
	IKESCaller* const c = Caller();
	return (c != nullptr) ? c->CallsOnMainThread() : 0;
}

bool KESCaller::CallInFlight()
{
	IKESCaller* const c = Caller();
	return c != nullptr && c->CallInFlight();
}

bool KESCaller::PressPending()
{
	IKESCaller* const c = Caller();
	return c != nullptr && c->PressPending();
}

bool KESCaller::ToolCallRunning()
{
	IKESCaller* const c = Caller();
	return c != nullptr && c->ToolCallRunning();
}

const char* KESCaller::HeldBack(const std::string& engine)
{
	IKESCaller* const c = Caller();
	return (c != nullptr) ? c->HeldBack(engine) : nil;
}

bool KESCaller::IsOwnWindow(void* hwnd)
{
	IKESCaller* const c = Caller();
	return c != nullptr && c->IsOwnWindow(hwnd);
}

bool KESCaller::ShowCommandLog(std::string& why)
{
	IKESCaller* const c = Caller();
	if (c != nullptr)
		return c->ShowCommandLog(why);
	why = "the command log's window is Kohaku MCP for Adobe InDesign's, and that plug-in is not at work here";
	return false;
}

int KESCaller::MainThreadDepth()
{
	return gDispatchDepth + KESCaller::CallsOnMainThread();
}


KESCaller::DispatchScope::DispatchScope(const char* what) : fOuter(gDispatching)
{
	++gDispatchDepth;
	gDispatching = what;
}

KESCaller::DispatchScope::~DispatchScope()
{
	--gDispatchDepth;
	gDispatching = fOuter;
	if (gDispatchDepth == 0)
	{
		IKESCaller* const c = Caller();
		if (c != nullptr)
			c->DispatchEnded();
	}
}

int KESCaller::DispatchDepth()
{
	return gDispatchDepth;
}

const char* KESCaller::DispatchNow()
{
	return gDispatching;
}


bool KESCaller::RefusesCommand(ICommand* cmd)
{
	IKESCommandListener* const l = Commands();
	return l != nullptr && l->Refuses(cmd);
}

void KESCaller::BeforeCommand(ICommand* cmd)
{
	IKESCommandListener* const l = Commands();
	if (l != nullptr)
		l->BeforeCommand(cmd);
}

void KESCaller::ValuesBefore(ICommand* cmd)
{
	IKESCommandListener* const l = Commands();
	if (l != nullptr)
		l->ValuesBefore(cmd);
}

void KESCaller::HistoryChanged(const ClassID& theChange)
{
	IKESCommandListener* const l = Commands();
	if (l != nullptr)
		l->HistoryChanged(theChange);
}

void KESCaller::FociMoved(IDataBase* db)
{
	IKESCommandListener* const l = Commands();
	if (l != nullptr)
		l->FociMoved(db);
}
