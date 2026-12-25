//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESHost - the plug-in built on this one (Kohaku MCP for Adobe InDesign), as this one sees it: one object, attached once, told
//  the moments of this plug-in's start and stop, and asked and told the rest through its parts.
//
//  This plug-in - "the scripting side": the DOM, Python, the watchers they are built on - starts and stops in KESStartupShutdown
//  and knows nothing of what is built on top of it: the server that programs outside InDesign call ("the door" in other files'
//  notes), its tools and their instruments. It asks the host, where there is one, what only such a caller can answer, and tells it
//  what happens. Each part is an interface of its own, in the header of the file here that asks it:
//
//    Documents    KESDocWatch.h     a document made, opened, closing, saved; an export; a script's start and end
//    Caller       KESCaller.h       is a call of its own at work, what may that not read, its own windows;
//                                      the command log's window opened
//    Commands     KESCaller.h       a gate in front of a command, and the moments around it
//    WriteGate    KESWriteGate.h    in front of a script's writes
//    TaskKeeper   KESTaskKeeper.h   a script's task start (that header is not in the public source)
//    Python       KESPythonHost.h   in front of a run of Python's, and what its scripts hand over and say
//
//  WITH NO HOST KES STANDS BY ITSELF: nobody calls, nothing is refused, kept or told. That is why there is one host with every
//  part, and not a slot for each: a slot left empty by mistake would answer the same way - a gate open, with nothing to see. A
//  part the host does not have does not compile.
//
//  ATTACHED IN EITHER ORDER. The two plug-ins start from startup services of their own, and InDesign calls those in an order
//  neither chooses. Attached before the scripting side has started, the host hears kStarted once it has; attached after, at once.
//  So it is attached from its startup service, never from a static object's constructor.
//
//  THE STOP IS THE SCRIPTING SIDE'S TO LEAD. The order in which things go matters - the server closes before Python stops, an
//  observer goes after the command watcher, the crash marker last - so the scripting side tells its moments, the host does its own
//  work at each, and is let go after the last.
//
//  Attach, Tell and At are the main thread's. Get is any thread's; what a part may be asked from another thread, its header says.
//  What the host throws is its own: nothing here catches it.
//
//========================================================================================

#ifndef __KESHost_h__
#define __KESHost_h__

#include "KESDoor.h"			// KES_API

class IKESCaller;
class IKESCommandListener;
class IKESDocumentListener;
class IKESPythonHost;
class IKESTaskKeeper;
class IKESWriteGate;

/** Implemented by what is built on the scripting side. */
class IKESHost
{
public:
	/** stage = one of KESHost::Stage. A value it does not know is ignored. */
	virtual void At(int stage) = 0;

	virtual IKESDocumentListener&	Documents() = 0;
	virtual IKESCaller&				Caller() = 0;
	virtual IKESCommandListener&		Commands() = 0;
	virtual IKESWriteGate&			WriteGate() = 0;
	virtual IKESTaskKeeper&			TaskKeeper() = 0;
	virtual IKESPythonHost&			Python() = 0;

protected:
	virtual ~IKESHost() {}
};

namespace KESHost
{
	/** The moments, in the order they are told. */
	enum Stage
	{
		kStarted = 1,				// the scripting side stands: the command watcher's guard, the import problems' handler, the purge watch

		kStopBegins = 11,			// nothing has stopped: the last moment a script can still be running
		kAfterPython = 12,			// Python has stopped: no script runs from here on
		kAfterCommandWatch = 13,	// the index, the command watcher, the log and the event timers are gone
		kAfterStores = 14,			// the purge watch, the kept clipboard, the pins, keep's stores and the recorder are gone
		kLast = 15					// the task starts' sources are let go: nothing of the scripting side is left
	};

	/** The host is told and asked from now on, until kLast. Never nil; not owned.
		@return false when it is not taken: a host is attached already, or the scripting side has begun to stop. */
	KES_API bool Attach(IKESHost* host);

	/** The host, or nil: none is attached, or the scripting side has stopped. */
	IKESHost* Get();

	/** Tells the host a moment, and lets it go after kLast. KESStartupShutdown's alone to call. */
	void Tell(Stage stage);
}

#endif // __KESHost_h__

// End, KESHost.h.
