//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KESUI) - startup/shutdown service for the scripting side's UI half.
//
//  It starts and stops the record of the person's recent actions (KESUIRepeat.h - app.kesWatchActions). What the MCP side's UI
//  half puts up and takes down is KIDMCPUIMcpStartup.cpp's.
//
//  ***** THIS IS A UI HALF'S SERVICE, AND kLazyStartupShutdownProviderImpl IS RIGHT HERE. *****
//  The model half (KESStartupShutdown.cpp) says kCMainThreadStartupShutdownProviderImpl instead,
//  because a startup/shutdown boss in a MODEL plug-in is called on the startup and shutdown of
//  every background thread as well. A UI plug-in is never loaded on one, so the plain lazy
//  provider is right here.
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IStartupShutdownService.h"

// General includes:
#include "CPMUnknown.h"

// Project includes:
#include "KESUIID.h"
#include "KESUIRepeat.h"			// the person's recent actions (2026-11-17): the watch and its observer, when the switch was left on

/** Implements IStartupShutdownService for the scripting side's UI half. */
class KESUIStartupShutdown : public CPMUnknown<IStartupShutdownService>
{
public:
	KESUIStartupShutdown(IPMUnknown* boss) : CPMUnknown<IStartupShutdownService>(boss) {}
	virtual ~KESUIStartupShutdown() {}

	virtual void Startup()
	{
		KESUIRepeat::Startup();			// every action's watch - only when app.kesWatchActions was left on
	}

	virtual void Shutdown()
	{
		KESUIRepeat::Shutdown();			// the recent actions' timers and observer (the watch went at PalettesClosing)
	}
};

/* CREATE_PMINTERFACE
   Binds the C++ implementation class onto its ImplementationID.
*/
CREATE_PMINTERFACE(KESUIStartupShutdown, kKESUIStartupShutdownImpl)

// End, KESUIStartupShutdown.cpp.
