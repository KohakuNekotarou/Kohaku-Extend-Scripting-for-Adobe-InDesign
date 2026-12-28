//========================================================================================
//
//  KESCaller.h
//
//  What this plug-in asks of a server that programs outside InDesign call, and what it tells it. The server is Kohaku MCP for
//  Adobe InDesign's, a plug-in beside this one - "the caller" below, and what such a program asked of it "a call". Two parts of
//  the host (KESHost.h):
//
//   IKESCaller           whether a call is at work, what a call may not read, the caller's own windows; and it opens the command
//                           log's window
//   IKESCommandListener  a gate in front of a command, and the moments around a command and the undo history
//
//  And the count of the script events this plug-in is telling now (DispatchScope), which it keeps itself.
//
//  WITH NO HOST KES STANDS BY ITSELF: no call at work, nothing held back, no window of the caller's, no command refused, nobody
//  told, no window for the command log.
//
//  A question that any thread may ask says so; it is asked without a lock. What a part throws is its own: nothing here catches
//  it.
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
	/** How many calls run on the main thread now. MAIN THREAD ONLY. */
	virtual int CallsOnMainThread() const = 0;

	/** The caller waits for the main thread to take or to end a call. False once it no longer waits, though the call may still
		run - CallsOnMainThread has that one. Any thread. */
	virtual bool CallInFlight() const = 0;

	/** A click or a key a call sends is on its way: the call runs, or InDesign has not taken it yet, or took it a moment ago.
		Any thread. */
	virtual bool PressPending() const = 0;

	/** A call of one of the server's tools is running. Any thread. */
	virtual bool ToolCallRunning() const = 0;

	/** nil while nothing is held back. Else what runs now may not read what another program left - its text on the clipboard:
		the words for the refusal, kept by the caller. What a call's script left to run later - an event's listener, an idle task -
		may be held back as the call was. MAIN THREAD ONLY.
		@param engine IN the name of the script engine that asks (UTF-8); empty when it is not known. */
	virtual const char* HeldBack(const std::string& engine) const = 0;

	/** Whether a top-level window (an HWND) is one the caller draws over InDesign - not InDesign's. Any thread. */
	virtual bool IsOwnWindow(void* hwnd) const = 0;

	/** The outermost DispatchScope has ended. MAIN THREAD ONLY. */
	virtual void DispatchEnded() = 0;

	/** Opens the command log's window, or brings it to the front (app.kesShowCommandLog) - this plug-in keeps the log and has no
		window for it. MAIN THREAD ONLY.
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
	const char* HeldBack(const std::string& engine);
	bool IsOwnWindow(void* hwnd);

	/** IKESCaller::ShowCommandLog; with no host: false, and why says whose window it is. */
	bool ShowCommandLog(std::string& why);

	/** The calls on the main thread and this plug-in's dispatches standing: anything above 0 is not a person's own action.
		MAIN THREAD ONLY. */
	int MainThreadDepth();

	/** A SCRIPT EVENT THIS PLUG-IN DISPATCHES, COUNTED AS A CALL IS. kesAfterCommand goes out at an idle moment and
		kesAfterTextChange from a lazy notification, both outside any call; and when a listener throws, InDesign shows its warning
		inside the dispatch. A call run under that warning as if at the top level can close the document the event is about; what
		still works on it then calls a deleted object, and InDesign goes down.
		So while a DispatchScope stands, MainThreadDepth counts it: a call that may change a document waits for the dispatch to
		end, or is refused at once while a dialog holds the user, the refusal naming the listener (DispatchNow). An event told at
		the top of the event loop waits too (KESCommandEvents::AtTheTop): kesAfterCommand is not told inside another event's
		listener. kesAfterTextChange is - what a kesAfterCommand listener writes is told as it is written.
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
