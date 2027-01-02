//========================================================================================
//
//  KESWriteGate.h
//
//  What this plug-in asks and tells in front of a script's writes and around its task starts: a part of the host (KESHost.h).
//  The one behind it is a server that programs outside InDesign call - "the caller", "a call": KESCaller.h.
//
//  A task start is a document kept as it stood before a job, to compare it with afterwards (app.kesTaskStart(); that part is not
//  in the public source). A call may leave the starts to its script's writes - a lazy call: each document's is taken in front of
//  the first write to it. So KESDomRequest asks here in front of every request that may write, and kesTaskEnd() tells in front
//  of letting a start go.
//
//  WITH NO HOST KES STANDS BY ITSELF: no lazy call, nothing refused, nobody told, never untouched since a start, and no other
//  way to take a start or to let one go.
//
//  What the gate throws is its own: nothing here catches it. MAIN THREAD ONLY, but for BeforeFile.
//
//========================================================================================

#ifndef __KESWriteGate_h__
#define __KESWriteGate_h__

#include <string>

class IDataBase;

class IKESWriteGate
{
public:
	/** The running call is a lazy one: each document's start is taken in front of its script's first write to it. */
	virtual bool LazyCall() = 0;

	/** In front of a write to db, whose start is taken here if none is held. @return "" to go on; else the write is refused with
		these words. */
	virtual std::string BeforeWrite(IDataBase* db) = 0;

	/** In front of a write whose documents the request does not name - a doScript, a paste, a book's synchronize: every
		document it may touch. @return "" or the refusal. */
	virtual std::string BeforeWriteAnywhere() = 0;

	/** In front of a menu action's invoke, its reference ("/menu-action[@id=2012934]") saying which: the documents it works
		on - none for the caller's own items. @return "" or the refusal. */
	virtual std::string BeforeMenuAction(const std::string& reference) = 0;

	/** In front of db's close: what was changed in it is compared with its start before that goes with the document.
		@param discards IN the close says itself that nothing is to be saved (SaveOptions.NO). */
	virtual void BeforeClose(IDataBase* db, bool discards) = 0;

	/** In front of a script letting go of a start - document.kesTaskEnd(): that document's (only); app.kesTaskEnd(): nil. */
	virtual void BeforeScriptLetsGo(IDataBase* only) = 0;

	/** Whether nothing was done in db since its start. */
	virtual bool UntouchedSinceStart(IDataBase* db) = 0;

	/** The caller's own way to take a start, in the words an answer names it ("a call's first write to the document"), or nil. */
	virtual const char* OtherWayToTake() const = 0;

	/** In front of a file this plug-in writes for a script - a picture, a transformation's result, what stood packed in a PDF - at
		the full path it is to stand at. Of this class alone, ANY THREAD. @return "" to go on; else the file is not written, for the
		reason in these words. */
	virtual std::string BeforeFile(const std::wstring& path) = 0;

protected:
	virtual ~IKESWriteGate() {}
};

namespace KESWriteGate
{
	// ---- IKESWriteGate's; with no host: false, "", nil, and nobody is told ----
	bool LazyCall();
	std::string BeforeWrite(IDataBase* db);
	std::string BeforeWriteAnywhere();
	std::string BeforeMenuAction(const std::string& reference);
	void BeforeClose(IDataBase* db, bool discards);
	void BeforeScriptLetsGo(IDataBase* only);
	bool UntouchedSinceStart(IDataBase* db);
	const char* OtherWayToTake();
	std::string BeforeFile(const std::wstring& path);

	/** While these stand, a script's writes go to documents a module of this plug-in opened for itself: no start is taken of them, and their
		close is told to nobody. begins: one more, or one less; none: all of them over (a script's run begins). Main thread. */
	void OwnWrites(bool begins);
	void NoOwnWrites();
	bool InOwnWrites();
}

#endif // __KESWriteGate_h__
