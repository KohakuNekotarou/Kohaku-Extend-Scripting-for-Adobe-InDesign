//========================================================================================
//
//  KESDocWatch.h
//
//  The scripting side's document responder: a document made, opened, closing, closed or saved, an export, a script's
//  start and end. What the scripting side does at each - its observers attach to a document that comes; the command
//  watch, the task start, the document index, kesUseCount, a recording and the rest let go of one that closes - and who
//  else is told.
//
//  WHAT IS BUILT ON TOP LISTENS (2026-12-21, the KES split's step 2b). The record of what happened to the documents -
//  what a tool's answer, ping and verify say - is KIDMCPDocRecord's, on the MCP side; it lived in this file
//  until then. This responder names its moments and the host's listener (KESHost.h) does its own
//  work at each. EACH MOMENT STANDS WHERE THAT WORK STOOD, so nothing that lets go of a closing document
//  changes its order: the task start reads the undo history as it lets go (KESTaskSource::Forget), and the task
//  start's step lets its command go before that (kClosing).
//
//  With no host the moments pass unheard.
//
//  A DOCUMENT'S OWN SIGNALS ON THE MAIN THREAD ONLY - a background task's own copy of a document opens and closes on
//  its thread (see Respond), and its moments are not told. The export and script signals are told on the thread they
//  came on: an export reports its end from where it ran.
//
//  The responder's rules: it never throws (an exception leaving it travels up through InDesign's own signal dispatch);
//  a closing document's name is taken at kBeforeCloseDoc or not at all (kAfterCloseDoc carries no document).
//
//========================================================================================

#ifndef __KESDocWatch_h__
#define __KESDocWatch_h__

#include <cstddef>
#include <string>

#include "KESDoor.h"			// KES_API

class ICommand;
class IDFile;
class ISignalMgr;

namespace KESDocWatch
{
	/** In the order a signal tells them. A moment is added at the end, never renumbered. */
	enum Moment
	{
		kAfterNew = 1,					// a document made - before the scripting side's observers attach to it
		kAfterOpen = 2,					// a document opened - the same
		kClosing = 3,					// before a close: the command watch and a recording have let go; the task start has not
		kClosingAfterTaskStart = 4,		// before a close: the task start has let go; the document index and the rest have not
		kClosingLast = 5,				// before a close: everything of the scripting side has let go
		kAfterClose = 6,				// the document is gone (the signal names none)
		kBeforeSave = 7,
		kAfterSave = 8,
		kAfterSaveAs = 9,
		kBeforeExport = 10,				// the export three on any thread
		kAfterExport = 11,
		kExportFailed = 12,
		kScriptBegins = 13,				// before a recording's own begin
		kScriptEnds = 14,				// before a recording's own end
		kAfterSaveACopy = 15			// a copy was written (CopyWritten; the signal names no document)
	};
}

/** Hears the moments above. Implemented by what is built on the scripting side. */
class IKESDocumentListener
{
public:
	/** signalMgr = the signal as InDesign sent it (IDocumentSignalData,
		IExportProviderSignalData - KESDocSignal.h reads the first).
		Must not throw: what the scripting side still has to do at that signal comes after it. */
	virtual void At(KESDocWatch::Moment moment, ISignalMgr* signalMgr) = 0;

	/** A save under a name is about to write over a file that is there and is not the document's own (KESDocWatch::BeforeCommand). Must not throw. */
	virtual void SavesOver(const IDFile& file) = 0;

protected:
	virtual ~IKESDocumentListener() {}
};

namespace KESDocWatch
{
	/** How many times a document came, went or was saved - made, opened, closing, saved, saved as - while no Quiet stood.
		FOR A PYTHON STEP (KESDomRequest): a step a document came, went or was saved in is not taken back - pass the
		 mark to DocumentsChangedSince after it. Not the record's mark: KIDMCPDocRecord::Mark pairs with its own Since.
		Counted on the main thread; read on any. */
	size_t Mark();

	/** Did the count move since sinceMark (a mark from Mark())? */
	bool DocumentsChangedSince(size_t sinceMark);

	/** At kAfterSaveAs: the size of the file of that name the save wrote over - 0 where none was there, or it was the document's own. Main thread. */
	KES_API unsigned long long WroteOver();

	/** At kAfterSaveACopy: the document's name and database, and the file the copy went to, UTF-8. Main thread. */
	struct Copy
	{
		std::string	fOf;
		const void*	fDoc;		///< compared, never followed
		std::string	fFile;
		Copy() : fDoc(nullptr) {}
	};
	KES_API const Copy& CopyWritten();

	/** A command about to run (KESCmdWatch): of a save under a name, the file that is there is looked at before it is written over. Main thread. */
	void BeforeCommand(ICommand* cmd);

	/** One more for Mark(), though a Quiet stands: a document opened and closed unseen inside a step is gone all the same, and the step is not
		thrown away around it. Main thread. */
	void CountUnseen();

	/** Whether a Quiet stands now. Any thread. */
	KES_API bool IsQuiet();

	/** While one exists, a document's coming and going is noticed by nobody: not by the count above, not by a listener's
		record (KIDMCPDocRecord asks IsQuiet).

		FOR DOCUMENTS THIS PLUG-IN OPENS ON ITS OWN BEHALF: the temporary sheet KIDMCPPdfShot puts a PDF page on, and
		the copies the import check reads (KESImportProblems). Without this, photographing an
		exported PDF would report a document opening and closing - and a caller reading
		"the open documents changed during this call" would reasonably conclude their own script
		had done it. An instrument that reports its own movements is worse than no instrument:
		the reader cannot tell which readings are theirs.

		IT SILENCES, IT DOES NOT DISCARD. Anything recorded before the guard was made is still
		there, and a mark still lines up across it, because nothing is removed.

		NOT FOR SILENCING A NOISY OPERATION. Anything the caller asked for must be recorded, or
		the record stops being the answer to "what just happened".

		Nested guards are counted, so an inner one cannot un-silence an outer one.
	*/
	class Quiet
	{
	public:
		KES_API Quiet();
		KES_API ~Quiet();

	private:
		Quiet(const Quiet&);
		Quiet& operator=(const Quiet&);
	};
}

#endif // __KESDocWatch_h__
