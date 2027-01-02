//========================================================================================
//
//  KESDocWatch.cpp
//
//  The scripting side's document responder (provider + responder), the count a Python step reads, Quiet, and the
//  host's listener told at each moment. See KESDocWatch.h.
//
//  What the scripting side does here: a document coming - kesAfterCommand's and kesAfterTextChange's observers attach; a
//  document closing - they, the command watch, the task start, the document index, kesUseCount and a recording let go of
//  it; a script's start and end - a recording ends with the script that began it. And one count of a document's coming,
//  going and saving (Mark, DocumentsChangedSince - KESDomRequest's step: a step a document came, went or was saved in
//  is not taken back).
//
//  The record of what happened to the documents, and everything that reads it, is KIDMCPDocRecord's (the MCP side, a
//  listener here); it stood in this file until 2026-12-21.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// ----- Interfaces -----
#include "ICommand.h"
#include "IDataBase.h"
#include "IDocument.h"					// GetUndoSupport - a document InDesign opened for itself
#include "IDocumentSignalData.h"		// the document six
#include "isignalmgr.h"					// lower case, as the SDK ships it
#include "ISysFileData.h"				// the file a save under a name writes (BeforeCommand)

// ----- Implementation -----
#include "CResponder.h"
#include "CServiceProvider.h"
#include "ErrorUtils.h"					// a save that failed
#include "IDThreadingPrimitives.h"		// IsMainThreadDomain - a document's own signals are taken on the main thread only
#include "K2Vector.h"
#include "PersistUtils.h"				// ::GetClass
#include "UIDList.h"
#include "UIDRef.h"

// ----- Signal IDs -----
#include "DocFrameworkID.h"				// kBefore/After/FailedExportSignalResponderService
#include "DocumentID.h"					// the document six
#include "ScriptingID.h"				// kBefore/AfterRunScriptSignalResponderService

#include <windows.h>					// GetFileAttributesExW - the file a save writes over

#include <atomic>
#include <cstring>					// _stricmp
#include <memory>
#include <string>

#include "KESID.h"
#include "KESDocWatch.h"
#include "KESDocSignal.h"			// DocNameFrom / DataBaseFrom - what a document signal is about
#include "FileUtils.h"					// SysFileToPMString - the file a Save a Copy writes
#include "KESHost.h"					// the host's listener, told each moment
#include "KESImageExport.h"			// DocumentClosing - a recording of the document that closes
#include "KESCmdWatch.h"				// ClearTouched - see the close case below for why it is called from here
#include "KESValuesToolShared.h"	// TaskForget - the task start's values go with their document
#include "KESIndex.h"		// Forget - a document's index goes with it (2026-11-17)
#include "KESKeptText.h"
#include "KESTextFoci.h"		// ForgetDocument - text_focus's marks go with their document (2026-10-28)
#include "KESTrial.h"		// NoteClosing - a trial's step is ended, not aborted, once a document closes in it (2026-10-28)
#include "KESTextEvents.h"	// Attach / Forget - kesAfterTextChange's observer on each document (2026-11-03)
#include "KESClickEvents.h"		// Forget - the click events' clicks on a closing document (2026-12-11)
#include "KESCommandEvents.h"	// Attach / Forget - kesAfterCommand's observer on each document (2026-11-09)
#include "KESStyleUse.h"		// Forget - kesUseCount's reading goes with its document (2026-11-07)

using KESDocSignal::DocNameFrom;
using KESDocSignal::DataBaseFrom;

namespace
{
/** A document made, opened, closing or saved while no Quiet stood (Mark). Counted on the main thread, where Respond takes
	a document's signals. */
std::atomic<size_t> gDocumentChanges(0);

/** How many Quiet guards are alive. A COUNT, NOT A FLAG - see KESDocWatch::Quiet. */
std::atomic<int> gQuiet(0);

/** The size of the file the last save under a name wrote over (WroteOver). Main thread only. */
unsigned long long gWroteOver = 0;

/** Tells the host's listener, where there is a host. */
void Tell(KESDocWatch::Moment moment, ISignalMgr* signalMgr)
{
	IKESHost* const host = KESHost::Get();
	if (host != nullptr)
		host->Documents().At(moment, signalMgr);
}

/** THE COPY A SAVE A COPY WRITES IS NOBODY'S DOCUMENT (measured in 21.6.1): between its before and after signals - both the
	original's - InDesign opens the new file unseen, saves it and closes it, and each of the three is signalled as any document's
	is: "opened x and closed it again", "saved with no task start". Known by the file the before signal names, then by its
	database until it closes. Main thread only.
	LET GO AT THE END OF THE SCRIPT THAT ASKED FOR IT TOO: a copy that failed may send no after signal, and its file, opened later
	by a person, is a document that came. The scripts that begin and end while the copy is written - an afterOpen listener's runs in
	the middle of it - are counted, and let go of nothing. */
std::string gCopyPath;				///< the file being written, UTF-8; empty when none is
IDataBase* gCopyDb = nil;			///< the copy, open - compared, never followed
bool gCopyClosing = false;			///< its close has begun: the after-close signal names no document
int gCopyScripts = 0;				///< the scripts begun since the copy was asked for, and not ended
KESDocWatch::Copy gCopy;			///< the copy asked for last (CopyWritten)

void LetGoOfTheCopy()
{
	gCopyPath.clear();
	gCopyDb = nil;
	gCopyClosing = false;
	gCopyScripts = 0;
}

/** Whether this signal is about the copy a Save a Copy under way is writing. */
bool IsCopyBeingWritten(const ServiceID& id, ISignalMgr* signalMgr)
{
	if (!IDThreading::IsMainThreadDomain())
		return false;
	switch (id.Get())
	{
		case kBeforeSaveACopyDocSignalResponderService:
		{
			InterfacePtr<IDocumentSignalData> data(signalMgr, UseDefaultIID());
			LetGoOfTheCopy();
			gCopyPath = (data != nil) ? FileUtils::SysFileToPMString(data->GetFile()).GetUTF8String() : std::string();
			gCopy.fOf = DocNameFrom(signalMgr);
			gCopy.fDoc = DataBaseFrom(signalMgr);
			gCopy.fFile = gCopyPath;
			return false;
		}
		case kAfterSaveACopyDocSignalResponderService:
			LetGoOfTheCopy();
			return false;
		case kBeforeRunScriptSignalResponderService:
			if (!gCopyPath.empty())
				++gCopyScripts;
			return false;
		case kAfterRunScriptSignalResponderService:
			if (gCopyScripts > 0)
				--gCopyScripts;
			else
				LetGoOfTheCopy();
			return false;

		case kAfterOpenDocSignalResponderService:
		{
			IDataBase* const db = gCopyPath.empty() ? nil : DataBaseFrom(signalMgr);
			const IDFile* const own = (db != nil) ? db->GetSysFile() : nil;
			if (own == nil || ::_stricmp(FileUtils::SysFileToPMString(*own).GetUTF8String().c_str(), gCopyPath.c_str()) != 0)
				return false;
			gCopyDb = db;
			return true;
		}
		case kBeforeSaveDocSignalResponderService:
		case kAfterSaveDocSignalResponderService:
		case kAfterSaveAsDocSignalResponderService:
			return gCopyDb != nil && DataBaseFrom(signalMgr) == gCopyDb;

		case kBeforeCloseDocSignalResponderService:
			if (gCopyDb == nil || DataBaseFrom(signalMgr) != gCopyDb)
				return false;
			gCopyDb = nil;
			gCopyClosing = true;
			return true;

		case kAfterCloseDocSignalResponderService:
		{
			const bool copy = gCopyClosing;
			gCopyClosing = false;
			return copy;
		}
		default:
			return false;
	}
}

/** One more for Mark - unless a Quiet stands (the plug-in's own documents). */
void Count()
{
	if (gQuiet.load() <= 0)
		++gDocumentChanges;
}

/** One InDesign opened for itself, hidden, to draw a placed .indd: its undo is partial. A step it came in is taken back as any other - it was
	not when the script then failed, and half a sheet of placed labels stood. (Its closing is counted: an abort is not to reach into a database
	that is gone.) */
bool OpenedForAPlacedFile(IDataBase* db)
{
	InterfacePtr<IDocument> doc(db, (db != nil) ? db->GetRootUID() : kInvalidUID, UseDefaultIID());
	return doc != nil && doc->GetUndoSupport() != IDocument::kFullUndoSupport;
}

} // anonymous namespace


// ***** THE RESPONDER *****
//
// CREATE_PMINTERFACE MUST BE AT FILE SCOPE. Putting it inside the anonymous namespace above
// gives the generated factory internal linkage, the NoStrip file cannot see it, and the build
// fails at link with LNK2019 while COMPILING CLEANLY. This plug-in has already paid for that
// lesson once.

/** The scripting side's work at document, export and script signals, and the moments it tells. */
class KESDocWatchResponder : public CResponder
{
	public:
		KESDocWatchResponder(IPMUnknown* boss) : CResponder(boss) {}
		virtual void Respond(ISignalMgr* signalMgr);
};

CREATE_PMINTERFACE(KESDocWatchResponder, kKESDocWatchResponderImpl)

void KESDocWatchResponder::Respond(ISignalMgr* signalMgr)
{
	// NOTHING LEAVES HERE. An exception thrown out of a responder travels up through
	// InDesign's signal dispatch, which is not a place that expects one.
	try
	{
		if (signalMgr == nil)
			return;

		// A DOCUMENT'S OWN SIGNALS ON THE MAIN THREAD ONLY (2026-10-11 - the open proposal of 2026-10-01, met again
		//  by read_extendscript). This is a model plug-in's responder, so a background task's thread calls it too - an
		//  export opens and closes ITS OWN COPY of the document there - and two things went wrong: the record said
		//  "closed <the document>" about the copy while the person's document stayed open (another plug-in's model/UI split),
		//  and the close case below ran
		//  main-thread bookkeeping (the command watch's flags, the marks' ledger, the Blue Pencil) from that
		//  thread. The export and script signals are still taken from any thread: an export reports its end from
		//  where it ran, and their listeners take their own locks.
		const ServiceID id = signalMgr->GetServiceID();
		const bool documentSignal = id == kAfterNewDocSignalResponderService || id == kAfterOpenDocSignalResponderService
			|| id == kBeforeCloseDocSignalResponderService || id == kAfterCloseDocSignalResponderService
			|| id == kBeforeSaveDocSignalResponderService
			|| id == kAfterSaveDocSignalResponderService || id == kAfterSaveAsDocSignalResponderService;
		if (documentSignal && !IDThreading::IsMainThreadDomain())
		{
			// ...but a copy's database still leaves the command watch's set as it closes: a background command during our
			//  own work can have put it there, and an address left behind can be handed to a document opened later and
			//  read as touched. ClearTouched takes the watch's own lock - the one part of
			//  the close case below that is safe off the main thread, and the only one a background copy has anything in.
			if (id == kBeforeCloseDocSignalResponderService)
			{
				KESCmdWatch::ClearTouched(DataBaseFrom(signalMgr));
				KESCmdWatch::LetGoOf(DataBaseFrom(signalMgr));
			}
			return;
		}

		// THE COPY A SAVE A COPY WRITES (IsCopyBeingWritten): quiet for this signal - what is let go of at a close still is.
		//  Counted all the same, before the guard stands: a Python step that wrote a file is not taken back.
		std::unique_ptr<KESDocWatch::Quiet> quiet;
		if (IsCopyBeingWritten(id, signalMgr))
		{
			Count();
			quiet.reset(new KESDocWatch::Quiet);
		}

		switch (id.Get())
		{
			case kAfterNewDocSignalResponderService:
				KESCmdWatch::NoteSavePoint(DataBaseFrom(signalMgr), false);	// what is done in it from here on is not saved
				Tell(KESDocWatch::kAfterNew, signalMgr);
				Count();
				KESTextEvents::Attach(DataBaseFrom(signalMgr));		// kesAfterTextChange (2026-11-03)
				KESCommandEvents::Attach(DataBaseFrom(signalMgr));	// kesAfterCommand (2026-11-09)
				break;

			case kAfterOpenDocSignalResponderService:
				KESCmdWatch::NoteSavePoint(DataBaseFrom(signalMgr), false);
				Tell(KESDocWatch::kAfterOpen, signalMgr);
				if (!OpenedForAPlacedFile(DataBaseFrom(signalMgr)))
					Count();
				KESTextEvents::Attach(DataBaseFrom(signalMgr));
				KESCommandEvents::Attach(DataBaseFrom(signalMgr));
				break;

			case kBeforeCloseDocSignalResponderService:
			{
				// THE NAME HAS TO BE TAKEN HERE. After the close it cannot be had at all.
				const std::string name = DocNameFrom(signalMgr);

				// AND SO DOES THE COMMAND WATCH'S ENTRY - SAME DEADLINE, WORSE CONSEQUENCE. A
				// database our own work touched leaves its ADDRESS in KESCmdWatch's set, and a freed
				// address gets reused: the next document opened can land on it and be reported as
				// touched by a call that never went near it (which is
				// the same hazard one layer down). (This named the staleness guard's "somebody else
				// edited this" until 2026-10-12, when that guard went.)
				// WHY FROM HERE, AND NOT FROM A RESPONDER OF ITS OWN: this plug-in already has a
				// responder standing at this exact signal. A second one would cost a boss, four
				// IDs and a resource entry to be told the same thing at the same moment.
				IDataBase* const closing = DataBaseFrom(signalMgr);
				KESCmdWatch::ClearTouched(closing);
				KESImageExport::DocumentClosing(closing);		// a recording of this document stops here (kesRecordWebP)

				// What is built on top lets go of ITS keeping of this address here: the marks, the dirty watch, the task
				//  start's step - before the task start below, which reads the undo history that step's command is in.
				Tell(KESDocWatch::kClosing, signalMgr);
				// ...and what is built on top lets go of what it keeps after the task start: the job, a call's values.
				Tell(KESDocWatch::kClosingAfterTaskStart, signalMgr);
				// And its document index (2026-11-17, KESIndex): the same address - a document opened later must not be
				// answered from this one's tables.
				KESIndex::Forget(closing);
				// And text_focus's marks on it (2026-10-28, KESTextFoci): let go while the document still stands - a focus
				//  is removed from its story's manager and released, which needs the story there.
				KESTextFoci::ForgetDocument(closing);
				// And the text objects a script holds (2026-12-30, KESKeptText): held on the document's text, let go with it.
				KESKeptText::Forget(closing);
				// And a trial's open step (2026-10-28, KESTrial): a document closing inside it means the step is ended, not
				//  aborted - told here, because an address compared afterwards cannot tell (a revert reopens at once).
				KESTrial::NoteClosing(name, closing);
				// And kesAfterTextChange's observer and counters (2026-11-03, KESTextEvents): detached while the document
				//  stands, and the address let go - a listener running now is told nothing more of this document.
				KESTextEvents::Forget(closing);
				// And kesAfterCommand's observer and what waits to be told (2026-11-09, KESCommandEvents) - the same way.
				KESCommandEvents::Forget(closing);
				// And the click events' clicks on it (2026-12-11, KESClickEvents).
				KESClickEvents::Forget(closing);
				// And kesUseCount's reading of its text (2026-11-07, KESStyleUse): the address may be the next document's.
				KESStyleUse::Forget(closing);

				// Last: what is built on top takes the closing document's name for the record, while it can still be had.
				Tell(KESDocWatch::kClosingLast, signalMgr);
				KESCmdWatch::LetGoOf(closing);
				Count();
				break;
			}

			case kAfterCloseDocSignalResponderService:
				Tell(KESDocWatch::kAfterClose, signalMgr);
				break;

			case kBeforeSaveDocSignalResponderService:
				Tell(KESDocWatch::kBeforeSave, signalMgr);
				break;

			case kAfterSaveDocSignalResponderService:
				// (Sent for a save that failed too - a file that cannot be written: its error is still standing, and the document still modified.)
				if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess && DataBaseFrom(signalMgr) != nil && DataBaseFrom(signalMgr)->IsModified())
					break;
				KESCmdWatch::NoteSavePoint(DataBaseFrom(signalMgr), true);	// (ChangedSinceSaved counts from here)
				Tell(KESDocWatch::kAfterSave, signalMgr);
				Count();
				break;

			case kAfterSaveAsDocSignalResponderService:
				KESCmdWatch::NoteSavePoint(DataBaseFrom(signalMgr), true);
				Tell(KESDocWatch::kAfterSaveAs, signalMgr);
				Count();
				break;

			case kAfterSaveACopyDocSignalResponderService:
				if (IDThreading::IsMainThreadDomain())
					Tell(KESDocWatch::kAfterSaveACopy, signalMgr);
				gCopy = KESDocWatch::Copy();
				break;

			// Export, including the failure - which nothing else reports.
			case kBeforeExportSignalResponderService:
				Tell(KESDocWatch::kBeforeExport, signalMgr);
				break;

			case kAfterExportSignalResponderService:
				Tell(KESDocWatch::kAfterExport, signalMgr);
				break;

			case kFailedExportSignalResponderService:
				Tell(KESDocWatch::kExportFailed, signalMgr);
				break;

			case kBeforeRunScriptSignalResponderService:
				Tell(KESDocWatch::kScriptBegins, signalMgr);
				KESImageExport::ScriptBegins();		// a recording ends with the script that began it (2026-11-13)
				break;

			case kAfterRunScriptSignalResponderService:
				Tell(KESDocWatch::kScriptEnds, signalMgr);
				KESImageExport::ScriptEnds();
				break;

			default:
				break;
		}
	}
	catch (...)
	{
		// Deliberately silent. A watcher that reports its own failure into a signal dispatch
		// would be a second failure on top of the first.
	}
}


// ***** THE SERVICE PROVIDER *****

/** Names the signals the responder above answers - all of them in every edition: with no host, the ones the
	scripting side has no work at pass through untold. */
class KESDocWatchServiceProvider : public CServiceProvider
{
	public:
		KESDocWatchServiceProvider(IPMUnknown* boss);

		virtual void		GetName(PMString* pName);
		virtual ServiceID	GetServiceID();
		virtual bool16		IsDefaultServiceProvider();
		virtual InstancePerX GetInstantiationPolicy();
		virtual bool16		HasMultipleIDs() const;
		virtual void		GetServiceIDs(K2Vector<ServiceID>& serviceIDs);

	private:
		K2Vector<ServiceID>	fIDs;
};

CREATE_PMINTERFACE(KESDocWatchServiceProvider, kKESDocWatchServiceProviderImpl)

KESDocWatchServiceProvider::KESDocWatchServiceProvider(IPMUnknown* boss)
	: CServiceProvider(boss)
{
	fIDs.clear();

	// The session's shape.
	fIDs.push_back(kAfterNewDocSignalResponderService);
	fIDs.push_back(kAfterOpenDocSignalResponderService);
	fIDs.push_back(kBeforeCloseDocSignalResponderService);	// the name, and what goes with the document (the close case)
	fIDs.push_back(kAfterSaveDocSignalResponderService);		// the count, and the record's
	fIDs.push_back(kAfterSaveAsDocSignalResponderService);
	fIDs.push_back(kAfterCloseDocSignalResponderService);		// the record's close
	fIDs.push_back(kBeforeSaveDocSignalResponderService);		// a save with no task start, said and copied first (KIDMCPTaskCopy, 2026-12-19)

	fIDs.push_back(kBeforeSaveACopyDocSignalResponderService);	// between these two InDesign opens, saves and closes the copy
	fIDs.push_back(kAfterSaveACopyDocSignalResponderService);

	// Export, including the failure - which nothing else reports.
	fIDs.push_back(kBeforeExportSignalResponderService);
	fIDs.push_back(kAfterExportSignalResponderService);
	fIDs.push_back(kFailedExportSignalResponderService);

	// Script boundaries - a script run's start and end, in the call's timeline. (They were noted as "where undo history is
	//  discarded" until 2026-11-06: what trimmed the histories between scripts was InDesign's low-memory purge, found on
	//  2026-10-17 - KESPurgeWatch counts it - not the script boundary.)
	fIDs.push_back(kBeforeRunScriptSignalResponderService);
	fIDs.push_back(kAfterRunScriptSignalResponderService);
}

void KESDocWatchServiceProvider::GetName(PMString* pName)
{
	pName->SetKey("KES Document Watch Responder Service");
}

ServiceID KESDocWatchServiceProvider::GetServiceID()
{
	// Never called while HasMultipleIDs returns kTrue, but it is pure virtual and must answer.
	return fIDs[0];
}

bool16 KESDocWatchServiceProvider::IsDefaultServiceProvider()
{
	return kFalse;
}

IK2ServiceProvider::InstancePerX KESDocWatchServiceProvider::GetInstantiationPolicy()
{
	return IK2ServiceProvider::kInstancePerSession;
}

bool16 KESDocWatchServiceProvider::HasMultipleIDs() const
{
	return kTrue;
}

void KESDocWatchServiceProvider::GetServiceIDs(K2Vector<ServiceID>& serviceIDs)
{
	serviceIDs = fIDs;
}


// ***** THE COUNT, QUIET *****

size_t KESDocWatch::Mark()
{
	return gDocumentChanges.load();
}

void KESDocWatch::CountUnseen()
{
	++gDocumentChanges;
}

unsigned long long KESDocWatch::WroteOver()
{
	return gWroteOver;
}

const KESDocWatch::Copy& KESDocWatch::CopyWritten()
{
	return gCopy;
}

void KESDocWatch::BeforeCommand(ICommand* cmd)
{
	// (Between a Save a Copy's signals the copy is saved too: that command names a file of its own, and has no saved-as told of it.)
	if (cmd == nil || ::GetClass(cmd) != kSaveAsDocCmdBoss)
		return;
	gWroteOver = 0;
	InterfacePtr<ISysFileData> data(cmd, IID_ISYSFILEDATA);
	if (data == nil)
		return;
	const IDFile target = data->GetSysFile();
	const UIDList* const items = cmd->GetItemList();
	IDataBase* const db = (items != nil) ? items->GetDataBase() : nil;
	const IDFile* const own = (db != nil) ? db->GetSysFile() : nil;
	if (own != nil && ::_stricmp(FileUtils::SysFileToPMString(*own).GetUTF8String().c_str(), FileUtils::SysFileToPMString(target).GetUTF8String().c_str()) == 0)
		return;
	WIN32_FILE_ATTRIBUTE_DATA there;
	if (::GetFileAttributesExW(KESImageExport::WideOf(target).c_str(), GetFileExInfoStandard, &there) && (there.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
	{
		gWroteOver = (static_cast<unsigned long long>(there.nFileSizeHigh) << 32) | there.nFileSizeLow;
		IKESHost* const host = KESHost::Get();
		if (host != nullptr)
			host->Documents().SavesOver(target);
	}
}

bool KESDocWatch::DocumentsChangedSince(size_t sinceMark)
{
	return gDocumentChanges.load() != sinceMark;
}

bool KESDocWatch::IsQuiet()
{
	return gQuiet.load() > 0;
}

KESDocWatch::Quiet::Quiet()
{
	++gQuiet;
}

KESDocWatch::Quiet::~Quiet()
{
	// Never below zero, as it was under its lock: a decrement that would go below is not made.
	int now = gQuiet.load();
	while (now > 0 && !gQuiet.compare_exchange_weak(now, now - 1))
	{
	}
}

// End, KESDocWatch.cpp.
