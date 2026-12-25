//========================================================================================
//
//  KESDispatch.h
//
//  The one way this plug-in's own script events go out to their listeners: kesAfterCommand (KESCommandEvents),
//  kesAfterTextChange (KESTextEvents), kesAfterDoubleClick and kesAfterMiddleClick (KESClickEvents),
//  kesAfterRecentActionsChange (KESRecentActions). When an event is told, and what it is about, is its watcher's; what holds
//  around every listener is here:
//
//   Pass      the watcher's pass over the events it has waiting
//   Listened  is there anybody to tell
//   Tell      one event told, and nothing a listener left standing
//   Settle    what the listeners asked for, done before the next event
//
//  MAIN THREAD ONLY.
//
//========================================================================================

#ifndef __KESDispatch_h__
#define __KESDispatch_h__

#include "IScriptEventTarget.h"

#include "KESCaller.h"			// DispatchScope

namespace KESDispatch
{
	/** From a watcher's first event to its last. It is counted as a call is (KESCaller::DispatchScope says why), and the
		watcher's own flag is true: what a listener does itself is not news to that watcher. Both end however the pass
		ends, an exception out of it included. */
	class Pass
	{
	public:
		/** @param what IN DispatchScope's words - a literal, kept by pointer.
			@param telling IN the watcher's flag; it outlives the pass. */
		Pass(const char* what, bool& telling);
		~Pass();
	private:
		KESCaller::DispatchScope	fScope;
		bool&						fTelling;
		Pass(const Pass&);
		Pass& operator=(const Pass&);
	};

	/** The application's scripting object as an event target; nil when there is none. */
	IScriptEventTarget* QueryApplicationTarget();

	/** Whether an event of this name - what addEventListener takes - would reach a listener on target or, with ancestors, on
		what holds it. A nil target reaches nobody. */
	bool Listened(const IScriptEventTarget* target, const char* name, bool ancestors);

	/** One event told: InDesign's own MutationEvent, about `property` of target. The global error state is afterwards what it
		was before: DispatchScriptEvent says a cancel or an error only through the global error code (IScriptEventTarget.h),
		and one left set rolls back the next command sequence. */
	void Tell(IScriptEventTarget* target, ScriptElementID event, ScriptID property);

	/** What the listeners of the event just told asked for, done before the next one. InDesign puts off a close that a listener
		asks of another document until the event is over (measured): the document stays open and listed, is told its waiting
		events after it, and under an alert of the listener's stands half-closed - no window, still listed. Here the close
		ends, and its kBeforeCloseDoc lets the document go. Nothing is run while a global error is set: a command run under
		one ends in a protective shutdown (CmdUtils.h).
		Only for an event told at the top of the event loop (KESCommandEvents::AtTheTop) - it runs commands. kesAfterTextChange is
		told inside InDesign's notification of the change, and does without. */
	void Settle();
}

#endif // __KESDispatch_h__
