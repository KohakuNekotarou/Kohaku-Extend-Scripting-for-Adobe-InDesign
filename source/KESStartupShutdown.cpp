//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (model half): startup and shutdown.
//
//  Everything of the scripting side that has to be standing before anybody asks starts here, and everything of it that
//  must not outlive this DLL stops here. What is built on top of the scripting side starts and stops at the moments
//  told from here (KESHost.h; the MCP side's are in KIDMCPMcpLifecycle.cpp).
//
//  ***** THE THREADING DECLARATION IS IN KES.fr, NOT HERE. ***** A startup/shutdown boss in a
//  model plug-in is called on the startup and shutdown of every background thread as well, so a
//  Shutdown() that stops a listening thread would stop it the first time any background work
//  finished. The resource says kCMainThreadStartupShutdownProviderImpl for that reason. Do not
//  add an "am I on the main thread" guard in here instead: a guard can also skip the real
//  shutdown, and the SDK gives a threading policy precisely so this can be said properly.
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
#include "KESClickEvents.h"			// Shutdown - the click events' timer (2026-12-11)
#include "KESRecentActions.h"		// Shutdown - the recent actions' event timer (2026-12-13)
#include "KESCommandEvents.h"		// Shutdown - the command event's timer (2026-11-09)
#include "KESLog.h"			// Shutdown - the command log's held command (2026-11-08)
#include "KESValuesToolShared.h"	// TaskReleasedAll - the task starts' values
#include "KESIndex.h"
#include "KESPurgeWatch.h"	// InDesign's memory purges, counted - a low-memory one trims every undo history (kesTrial reads them too)
#include "KESDefaultsSize.h"	// the Defaults' size at startup, for ping
#include "KESClipboard.h"	// Shutdown - a kept clipboard
#include "KESTextFoci.h"		// Shutdown - text_focus's marks (story.kesPin's)
#include "KESKeep.h"			// Shutdown - keep's stores (app.kesKeep's)
#include "KESImageExport.h"	// Shutdown - a recording left going (kesRecordWebP), and the file it last wrote
#include "KESPythonLang.h"	// Shutdown - a Python that scripts started: what its scripts left to be done at the end (2026-11-13)
#include "KESImportProblems.h"	// Install / Shutdown - what InDesign skipped reading an IDML or a snippet: the INX error handler (2026-12-17)
#include "KESValidateFile.h"	// Shutdown - the schema app.kesValidateFile holds (2026-12-23)

/** Implements IStartupShutdownService for the model half of Kohaku Extend Scripting for Adobe InDesign. */
class KESStartupShutdown : public CPMUnknown<IStartupShutdownService>
{
public:
	KESStartupShutdown(IPMUnknown* boss) : CPMUnknown<IStartupShutdownService>(boss) {}
	virtual ~KESStartupShutdown() {}

	/** Starts what has to be standing before anybody asks: the command watcher's guard, the import problems' handler,
	    the Defaults' size and the purge watch - and then tells that it stands (KESHost::kStarted).

	    KESCmdWatch::Install() PUTS AN INTERCEPTOR ON THE PATH OF EVERY COMMAND, FOR THE
	    WHOLE SESSION, and that is deliberate rather than an oversight - see rule 3 in
	    KESCmdWatch.h. What is resident is the guard (one flag per database, set from a callback
	    that runs anyway); the RECORDER, which copies an item list per command, stays opt-in and is
	    still switched on by verify action="watch". The guard has to be in place before the event
	    it reports, because that event is a person typing into the document and they do not arm
	    instruments first. It returns kCmdNotHandled for every command but the two it refuses (a paste from the
	    clipboard through the door, a save inside a trial's or a read's step - KESCmdWatch.h rule 1), so any
	    other command's fate is the same as if this plug-in were absent. */
	virtual void Startup()
	{
		KESCmdWatch::Install();
		// (2026-12-17) What InDesign skipped reading an IDML or a snippet - its reader's error handler installed, after the one
		//  there (KESImportProblems).
		KESImportProblems::Install();
		// (2026-10-28) The Defaults' size as InDesign started - what ping measures its growth against (KESDefaultsSize) - and
		//  where the file is, which app.kesDefaultsSize reads.
		KESDefaultsSize::Remember();
		// (2026-10-17) Counting from the start: a purge before anybody connects trims histories a later reading meets - and
		//  one in the middle of app.kesTrial trims the undo history the trial compares (KESTrial).
		KESPurgeWatch::Startup();
		KESHost::Tell(KESHost::kStarted);
	}

	/** Lets everything of the scripting side go, telling the moments of KESHost between - each line's note says
	    what it must come after.

	    The task start's clone (or, in a build without it, the private scrap) is let go near the end
	    (KESTaskSource::DropAll - a clone is deleted only while its document still answers; the scrap's Cleanup
	    removes the scrap's file). */
	virtual void Shutdown()
	{
		KESHost::Tell(KESHost::kStopBegins);
		KESPythonLang::Shutdown();	// Python, when a script started it (2026-11-13) - after the door, so no script can start: atexit functions, files left open
		KESHost::Tell(KESHost::kAfterPython);	// the MCP side's values tool lets go here, the task starts' values with it
		KESIndex::Shutdown();		// the document indexes' databases (2026-11-17) - after the door, so no statement can come
		KESImportProblems::Shutdown();	// the INX error handler's creator - a function of this DLL's - taken out (2026-12-17)
		KESValidateFile::Shutdown();	// the schema a check read (2026-12-23) - its memory given back
		KESCmdWatch::Shutdown();
		KESLog::Shutdown();			// the command log's held outer command (2026-11-08) - after the interceptor is gone
		KESCommandEvents::Shutdown();	// the command event's timer (2026-11-09) - it holds a function of this DLL's
		KESClickEvents::Shutdown();		// the click events' timer (2026-12-11) - the same
		KESRecentActions::Shutdown();	// the recent actions' event timer (2026-12-13) - the same
		KESHost::Tell(KESHost::kAfterCommandWatch);
		KESPurgeWatch::Shutdown();	// before this DLL goes: InDesign's next purge would call into it
		KESClipboard::Shutdown();	// a kept clipboard (2026-10-28) - its bytes are this DLL's
		KESTextFoci::Shutdown();		// text_focus's marks (2026-10-28) - a focus of this DLL's class must not outlive it
		KESKeep::Shutdown();			// keep's stores (2026-10-28) - their controllers are this DLL's class
		KESImageExport::Shutdown();	// a recording left going, and the file the last one wrote (2026-11-13) - fresh values
		KESHost::Tell(KESHost::kAfterStores);
		KESHost::Tell(KESHost::kLast);
	}
};

/* CREATE_PMINTERFACE
   Binds the C++ implementation class onto its ImplementationID.
*/
CREATE_PMINTERFACE(KESStartupShutdown, kKESStartupShutdownImpl)

// End, KESStartupShutdown.cpp.
