//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (model half): startup and shutdown.
//
//  Everything of the scripting side that has to be standing before anybody asks starts here, and everything of it that
//  must not outlive this DLL stops here. What is built on top of the scripting side starts and stops at the moments
//  told from here (KESHost.h; the MCP side's are in KIDMCPMcpLifecycle.cpp).
//
//  THE THREADING DECLARATION IS IN KES.fr, NOT HERE. A startup/shutdown boss in a model plug-in is called on the startup and
//  shutdown of every background thread as well, so Shutdown() would let go of what the whole session uses the first time any
//  background work finished. The resource says kCMainThreadStartupShutdownProviderImpl for that reason. Do not add an "am I on
//  the main thread" guard in here instead: a guard can also skip the real shutdown.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IStartupShutdownService.h"

// General includes:
#include "CPMUnknown.h"

// Project includes:
#include "KESID.h"
#include "KESHost.h"			// the moments below, told to what is built on top
#include "KESCmdWatch.h"
#include "KESClickEvents.h"			// Shutdown - the click events' timer
#include "KESRecentActions.h"		// Shutdown - the recent actions' event timer
#include "KESCommandEvents.h"		// Shutdown - the command event's timer
#include "KESLog.h"			// Shutdown - the command log's held command
#include "KESIndex.h"
#include "KESPurgeWatch.h"	// InDesign's memory purges, counted - a low-memory one trims every undo history (kesTrial reads them too)
#include "KESDefaultsSize.h"	// the Defaults' size at startup, for ping
#include "KESClipboard.h"	// Shutdown - a kept clipboard
#include "KESTextFoci.h"		// Shutdown - the pins (text.kesPin)
#include "KESKeep.h"			// Shutdown - the kept copies (app.kesKeep)
#include "KESImageExport.h"	// Shutdown - a recording left going (kesRecordWebP), and the file it last wrote
#include "KESPythonLang.h"	// Shutdown - a Python that scripts started: what its scripts left to be done at the end
#include "KESImportProblems.h"	// Install / Shutdown - what InDesign skipped reading an IDML or a snippet: the INX error handler

/** Implements IStartupShutdownService for the model half of Kohaku Extend Scripting for Adobe InDesign. */
class KESStartupShutdown : public CPMUnknown<IStartupShutdownService>
{
public:
	KESStartupShutdown(IPMUnknown* boss) : CPMUnknown<IStartupShutdownService>(boss) {}
	virtual ~KESStartupShutdown() {}

	/** Starts what has to be standing before anybody asks: the command watcher's guard, the import problems' handler,
	    the Defaults' size and the purge watch - and then tells that it stands (KESHost::kStarted).

	    KESCmdWatch::Install() PUTS AN INTERCEPTOR ON THE PATH OF EVERY COMMAND, FOR THE WHOLE SESSION, and that is
	    deliberate - rule 3 in KESCmdWatch.h. What is resident is the guard (one flag per database, set from a callback that
	    runs anyway); the RECORDER, which copies an item list per command, runs only when it is asked for. The guard has to be
	    in place before the event it reports: a person typing into the document. The interceptor returns kCmdNotHandled for
	    every command but the two it refuses (a paste from the clipboard through the door, a save inside a trial's or a read's
	    step - rule 1 there), so any other command's fate is the same as if this plug-in were absent. */
	virtual void Startup() override
	{
		KESCmdWatch::Install();
		// What InDesign skipped reading an IDML or a snippet - its reader's error handler installed, after the one
		//  there (KESImportProblems).
		KESImportProblems::Install();
		// The Defaults' size as InDesign started - what ping measures its growth against (KESDefaultsSize) - and
		//  where the file is, which app.kesDefaultsSize reads.
		KESDefaultsSize::Remember();
		// Counting from the start: a purge before anybody connects trims histories a later reading meets - and
		//  one in the middle of app.kesTrial trims the undo history the trial compares (KESTrial).
		KESPurgeWatch::Startup();
		KESHost::Tell(KESHost::kStarted);
	}

	/** Lets everything of the scripting side go, telling the moments of KESHost between - each line's note says
	    what it must come after.

	    The task starts' clones are let go near the end (KESTaskSource::DropAll - a clone is deleted only while its document
	    still answers). */
	virtual void Shutdown() override
	{
		KESHost::Tell(KESHost::kStopBegins);
		KESPythonLang::Shutdown();	// Python, when a script started it - after the door, so no script can start: atexit functions, files left open
		KESHost::Tell(KESHost::kAfterPython);	// the MCP side's values tool lets go here, the task starts' values with it
		KESIndex::Shutdown();		// the document indexes' databases - after the door, so no statement can come
		KESImportProblems::Shutdown();	// the INX error handler's creator - a function of this DLL's - taken out
		KESCmdWatch::Shutdown();
		KESLog::Shutdown();			// the command log - after the interceptor is gone
		KESCommandEvents::Shutdown();	// the command event's timer - it holds a function of this DLL's
		KESClickEvents::Shutdown();		// the click events' timer - the same
		KESRecentActions::Shutdown();	// the recent actions' event timer - the same
		KESHost::Tell(KESHost::kAfterCommandWatch);
		KESPurgeWatch::Shutdown();	// before this DLL goes: InDesign's next purge would call into it
		KESClipboard::Shutdown();	// a kept clipboard - its bytes are this DLL's
		KESTextFoci::Shutdown();		// the pins - a focus of this DLL's class must not outlive it
		KESKeep::Shutdown();			// the kept copies' stores - their controllers are this DLL's class
		KESImageExport::Shutdown();	// a recording left going, and the file the last one wrote - fresh values
		KESHost::Tell(KESHost::kAfterStores);
		KESHost::Tell(KESHost::kLast);
	}
};

/* CREATE_PMINTERFACE
   Binds the C++ implementation class onto its ImplementationID.
*/
CREATE_PMINTERFACE(KESStartupShutdown, kKESStartupShutdownImpl)

// End, KESStartupShutdown.cpp.
