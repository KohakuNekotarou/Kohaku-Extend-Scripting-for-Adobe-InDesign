//========================================================================================
//
//  KESCaller.h
//
//  What the scripting side asks of a plug-in that calls into InDesign from outside it (the MCP side), and tells it - two
//  parts of the host (KESHost.h):
//
//   IKESCaller           whether a call of its own is at work, what such a call may not read, its own windows; and it opens the
//                           command log's window
//   IKESCommandListener  a gate in front of a command, and the moments around a command and the undo history
//
//  And the count of this plug-in's own script-event dispatches (DispatchScope), which the scripting side keeps itself.
//
//  WITH NO HOST - KES WITHOUT KOHAKU MCP FOR ADOBE INDESIGN: no call at work, nothing held back, no window of its own,
//   no command refused, nothing told, no window of the command log. (2026-12-21, the KES split's step 2c: these were calls into the MCP
//   side.)
//
//  A question that is not the main thread's alone says so; it is asked without a lock. What a part throws is its own:
//  nothing here catches it.
//
//========================================================================================

#ifndef __KESCaller_h__
#define __KESCaller_h__

#include <string>

#include "KESDoor.h"			// KES_API

class ICommand;
class IDataBase;

/** Questions about the caller. */
class IKESCaller
{
public:
	/** How many of its requests run on the main thread now. MAIN THREAD ONLY. */
	virtual int CallsOnMainThread() const = 0;

	/** A call of its own has begun and not ended - on any thread, its caller waiting or not. Any thread. */
	virtual bool CallInFlight() const = 0;

	/** A press it posted has not yet been taken, or was taken a moment ago. Any thread. */
	virtual bool PressPending() const = 0;

	/** One of its tool calls is running. Any thread. */
	virtual bool ToolCallRunning() const = 0;

	/** nil when nothing is held back now; else why what came from outside InDesign is held back from the caller - words for
		a refusal, kept by the caller. MAIN THREAD ONLY. */
	virtual const char* HeldBack() const = 0;

	/** Whether a top-level window (an HWND) is one of its own over InDesign - not InDesign's. */
	virtual bool IsOwnWindow(void* hwnd) const = 0;

	/** The outermost DispatchScope has ended. MAIN THREAD ONLY. */
	virtual void DispatchEnded() = 0;

	/** Opens the command log's window, or brings it to the front (app.kesShowCommandLog) - the scripting side keeps the log and
		has no window. MAIN THREAD ONLY.
		@param why OUT why it was not opened. */
	virtual bool ShowCommandLog(std::string& why) = 0;

protected:
	virtual ~IKESCaller() {}
};

/** A gate in front of a command and the moments around it. */
class IKESCommandListener
{
public:
	/** First, on the main thread only: true - the command does not run (the interceptor answers kCmdHandled) and is not
		recorded. */
	virtual bool Refuses(ICommand* cmd) = 0;

	/** Then, on the main thread only, for a command not refused. */
	virtual void BeforeCommand(ICommand* cmd) = 0;

	/** A command the command watch records, still in front of it - outside the watch's lock. Any thread. */
	virtual void ValuesBefore(ICommand* cmd) = 0;

	/** Each message of a document's undo history, as the command events' observer hears it. MAIN THREAD ONLY. */
	virtual void HistoryChanged(const ClassID& theChange) = 0;

	/** A story of db changed (a lazy notification), before the script listeners are told. MAIN THREAD ONLY. */
	virtual void FociMoved(IDataBase* db) = 0;

protected:
	virtual ~IKESCommandListener() {}
};

namespace KESCaller
{
	// ---- the questions (IKESCaller); with no host: 0, false, nil ----
	int CallsOnMainThread();
	bool CallInFlight();
	bool PressPending();
	bool ToolCallRunning();
	const char* HeldBack();
	bool IsOwnWindow(void* hwnd);

	/** IKESCaller::ShowCommandLog; with no host: false, and why says whose window it is. */
	bool ShowCommandLog(std::string& why);

	/** The caller's requests on the main thread and this plug-in's dispatches standing: anything above 0 is not a person's
		own action. MAIN THREAD ONLY. */
	int MainThreadDepth();

	/** A SCRIPT EVENT THIS PLUG-IN DISPATCHES, COUNTED AS A CALL IS (2026-11-09 - InDesign shut down under it): kesAfterCommand
		goes out at an idle moment and kesAfterTextChange from a lazy notification - both outside any call - and a listener that
		throws has InDesign show its warning (CScriptEventTarget::ExecuteHandlerList -> CAlert::WarningAlertWithDontShowAgain)
		INSIDE the dispatch. Calls were run inside that dialog as at the top level; one that closed a document under the event
		ended in KESValuesTool::CallEnded on a dead object (purecall - %TEMP%\KohakuInDesignMCP-crash-report-20261109-231602.xml).
		While a DispatchScope stands, MainThreadDepth counts it: a call that may change a document waits for the dispatch to end,
		or is refused at once while a dialog holds the user (KIDMCPMcp names the listener). And a script event waits while one
		stands - kesAfterCommand and kesAfterTextChange do not run inside each other's listeners (KESCommandEvents' AtTheTop).
		The outermost one's end is told to the caller (IKESCaller::DispatchEnded). MAIN THREAD ONLY. */
	class DispatchScope
	{
	public:
		/** @param what IN what is being dispatched, for the refusal ("a kesAfterCommand listener") - a literal, kept by pointer. */
		explicit DispatchScope(const char* what);
		~DispatchScope();
	private:
		const char* fOuter;
		DispatchScope(const DispatchScope&);
		DispatchScope& operator=(const DispatchScope&);
	};

	/** How many DispatchScopes stand. MAIN THREAD ONLY. */
	KES_API int DispatchDepth();

	/** The innermost DispatchScope's words, or nil when none stands. MAIN THREAD ONLY. */
	KES_API const char* DispatchNow();

	// ---- the command moments (IKESCommandListener); with no host nothing is refused and nobody hears ----
	bool RefusesCommand(ICommand* cmd);
	void BeforeCommand(ICommand* cmd);
	void ValuesBefore(ICommand* cmd);
	void HistoryChanged(const ClassID& theChange);
	void FociMoved(IDataBase* db);
}

#endif // __KESCaller_h__
