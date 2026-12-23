//========================================================================================
//
//  KESWriteGate.h
//
//  What the scripting side tells, in front of a script's writes and around its task starts, a plug-in that calls into
//  InDesign from outside it (the MCP side) - a part of the host (IKESWriteGate, KESHost.h). A call of its own may
//  have the running script take each document's task start at its first write to it (a lazy call): the scripting side's DOM
//  request (KESDomRequest) tells it in front of each request that may write, and app.kesTaskEnd() in front of letting go.
//
//  WITH NO HOST KES STANDS BY ITSELF: no lazy call, nothing refused, nothing told, never
//   untouched since a start, and no other way to take or let go of a start to name. (2026-12-22, the KES split's step 2d:
//   these were calls into KIDMCPTaskGate.)
//
//  What the gate throws is its own: nothing here catches it. MAIN THREAD ONLY.
//
//========================================================================================

#ifndef __KESWriteGate_h__
#define __KESWriteGate_h__

#include <string>

class IDataBase;

class IKESWriteGate
{
public:
	/** The running call's script takes each document's start at its first write to it. */
	virtual bool LazyCall() = 0;

	/** In front of a write to db. @return "" to go on; else why its start could not be taken - the write is refused with
		these words. */
	virtual std::string BeforeWrite(IDataBase* db) = 0;

	/** In front of a write whose documents the request does not name - a doScript, a paste, a book's synchronize: every
		document the job may touch. @return "" or the refusal. */
	virtual std::string BeforeWriteAnywhere() = 0;

	/** In front of a menu action's invoke, its reference ("/menu-action[@id=2012934]") saying which: the documents it works
		on - none for the caller's own items. @return "" or the refusal. */
	virtual std::string BeforeMenuAction(const std::string& reference) = 0;

	/** In front of db's close: what the job changed in it is compared before its start goes with it. */
	virtual void BeforeClose(IDataBase* db) = 0;

	/** In front of a script letting go of a start - document.kesTaskEnd(): that document's (only); app.kesTaskEnd(): nil. */
	virtual void BeforeScriptLetsGo(IDataBase* only) = 0;

	/** Whether nothing was done in db since its start. */
	virtual bool UntouchedSinceStart(IDataBase* db) = 0;

	/** The caller's own way to take a start and to let one go, in the words an answer names them ("a call's first write to the
		document"), or nil. */
	virtual const char* OtherWayToTake() const = 0;
	virtual const char* OtherWayToLetGo() const = 0;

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
	void BeforeClose(IDataBase* db);
	void BeforeScriptLetsGo(IDataBase* only);
	bool UntouchedSinceStart(IDataBase* db);
	const char* OtherWayToTake();
	const char* OtherWayToLetGo();
}

#endif // __KESWriteGate_h__
