//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - run_extendscript trial=true. See KESTrial.h.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IApplication.h"
#include "IBoolData.h"				// RefusesBook - whether InDesign started the numbering itself
#include "ICommand.h"				// RefusesSave - the command's class
#include "ICommandSequence.h"		// IAbortableCmdSeq
#include "IDataBase.h"
#include "IDocument.h"
#include "IDocumentList.h"
#include "IHierarchy.h"
#include "IMasterSpreadList.h"
#include "IPageList.h"
#include "ISession.h"
#include "ISpreadList.h"
#include "IStoryList.h"
#include "ITextModel.h"
#include "IExtendScriptUtils.h"		// RunScriptInEngine - app.kesTrial's job (and RunScriptParams)
#include "IScriptCoreFunctor.h"		// a function handed to kesTrial - whose language's it is
#include "IScriptEngine.h"			// the engine of the script that called kesTrial
#include "IScriptError.h"			// what a Python function's failure said, on its request data
#include "IScriptRequestData.h"
#include "IScriptRunner.h"			// a Python function handed to kesTrial - called through its own language's runner
#include "ScriptReturnData.h"
#include "Utils.h"
#include "HyperlinkID.h"			// kBookUpdateXRefCmdBoss
#include "BookID.h"					// a book's commands - RefusesBook
#include "DocumentID.h"				// kSaveDocCmdBoss, kSaveAsDocCmdBoss, kSaveACopyCmdBoss - refused inside a step (RefusesSave)

// General includes:
#include "CmdUtils.h"
#include "ErrorUtils.h"
#include "PersistUtils.h"			// ::GetDataBase
#include "PMString.h"

#include <algorithm>
#include <atomic>
#include <sstream>
#include <vector>

// Project includes:
#include "KESID.h"				// kKESPythonFunctorBoss - a Python function is its own language's to run
#include "KESCmdWatch.h"			// Quiet - app.kesTrial's job is not the calling script's work (RunForScript)
#include "KESCommandEvents.h"	// Recorded / ThrowAwaySince / Aborting - a trial's commands are not told (2026-11-17)
#include "KESTextEvents.h"		// TrialBegan / TrialAborting / TrialThrownAway / TrialKept - nor its text edits
#include "KESTextFocus.h"		// Settle
#include "KESTextRead.h"			// WholeCodePoints
#include "KESOwnWork.h"			// Housekeeping - nor by what records on top
#include "KESPythonLang.h"		// CalledForValue - a Python function's value and failure come back to the trial
#include "KESTrial.h"

namespace
{
	const int kMostDocuments = 12;
	const long long kMostHashed = 3000000;		// characters hashed in all; past this a reading says it did not hash

	// WHAT THE DOCUMENT WATCH TOLD WHILE THE STEP WAS OPEN (NoteClosing). Main thread only: the watch takes a document's
	//  signals on the main thread alone (KESDocWatch), and a trial runs there.
	bool						gOpen = false;
	std::vector<std::string>	gClosed;			// ...of those open as the step began
	std::vector<const void*>	gAtBegin;			// their databases, compared and never followed
	std::atomic<int>			gSavesRefused(0);	// RefusesSave's count, taken by TakeRefused
	std::atomic<int>			gBooksRefused(0);	// RefusesBook's: what a script asked of a book
	std::atomic<int>			gNumberingsLeft(0);	// RefusesBook's: the numberings InDesign started itself, passed over

	IDocumentList* QueryDocuments()
	{
		ISession* const session = GetExecutionContextSession();
		InterfacePtr<IApplication> application((session != nil) ? session->QueryApplication() : nil);
		return (application != nil) ? application->QueryDocumentList() : nil;
	}

	/** The open document whose database is db - compared, never followed. nil when none is. */
	IDocument* OpenDocumentOf(IDataBase* db)
	{
		InterfacePtr<IDocumentList> documents(QueryDocuments());
		for (int32 i = 0; documents != nil && i < documents->GetDocCount(); ++i)
		{
			IDocument* const doc = documents->GetNthDoc(i);
			if (doc != nil && ::GetDataBase(doc) == db)
				return doc;
		}
		return nil;
	}

	int ItemsOf(IDataBase* db, UID spread)
	{
		InterfacePtr<IHierarchy> spreadH(db, spread, UseDefaultIID());
		int n = 0;
		for (int32 l = 0; spreadH != nil && l < spreadH->GetChildCount(); ++l)
		{
			InterfacePtr<IHierarchy> layer(spreadH->QueryChild(l));
			if (layer != nil)
				n += layer->GetChildCount();
		}
		return n;
	}

	KESTrial::Reading Read(IDocument* doc, long long& hashedSoFar)
	{
		KESTrial::Reading r;
		IDataBase* const db = ::GetDataBase(doc);
		r.fDb = db;
		PMString name;
		doc->GetName(name);
		name.SetTranslatable(kFalse);
		r.fName = name.GetUTF8String();
		r.fModified = db->IsModified() != kFalse;
		InterfacePtr<IPageList> pages(doc, UseDefaultIID());
		r.fPages = (pages != nil) ? pages->GetPageCount() : -1;
		InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
		for (int32 s = 0; spreads != nil && s < spreads->GetSpreadCount(); ++s)
			r.fItems += ItemsOf(db, spreads->GetNthSpreadUID(s));
		InterfacePtr<IMasterSpreadList> masters(doc, UseDefaultIID());
		for (int32 m = 0; masters != nil && m < masters->GetMasterSpreadCount(); ++m)
			r.fItems += ItemsOf(db, masters->GetNthMasterSpreadUID(m));
		InterfacePtr<IStoryList> stories(doc, UseDefaultIID());
		unsigned long long hash = 1469598103934665603ULL;		// FNV-1a
		const int32 count = (stories != nil) ? stories->GetUserAccessibleStoryCount() : 0;
		r.fStories = count;
		for (int32 i = 0; i < count; ++i)
		{
			InterfacePtr<ITextModel> model(stories->GetNthUserAccessibleStoryUID(i), UseDefaultIID());
			if (model == nil)
				continue;
			r.fChars += model->TotalLength();
			if (hashedSoFar + model->TotalLength() > kMostHashed)
			{
				r.fHashed = false;
				continue;
			}
			std::vector<int32> cps;
			KESTextRead::WholeCodePoints(model, cps);
			hashedSoFar += static_cast<long long>(cps.size());
			for (size_t k = 0; k < cps.size(); ++k)
			{
				hash ^= static_cast<unsigned long long>(static_cast<uint32>(cps[k]));
				hash *= 1099511628211ULL;
			}
			hash ^= 0xFFULL;		// a story's end, so moving text between stories changes the hash
			hash *= 1099511628211ULL;
		}
		r.fHash = hash;
		r.fSeal = KESHistorySeal::Read(doc);
		return r;
	}

	bool SameSeal(const KESHistorySeal::Seal& a, const KESHistorySeal::Seal& b)
	{
		return a.fRead && b.fRead && a.fUndo == b.fUndo && a.fRedo == b.fRedo && a.fTopUndo == b.fTopUndo
			&& a.fTopRedo == b.fTopRedo;
	}

	/** What differs between two readings of one document, "" when nothing does. purged: a low-memory purge came in
		between - then an undo history that is only SHORTER (fewer undo steps, the redo as it was) is the purge's, said in
		trimmed and not counted. The steps to redo gone, and nothing else of the history changed, are counted in redoGone and are
		no difference of the document's (2026-12-26): a command empties the redo side, and an abort does not bring it back. */
	std::string Differences(const KESTrial::Reading& a, const KESTrial::Reading& b, bool purged, std::string& trimmed, int& redoGone)
	{
		std::ostringstream o;
		const char* sep = "";
		if (a.fPages != b.fPages)		{ o << sep << "pages " << a.fPages << " -> " << b.fPages; sep = ", "; }
		if (a.fItems != b.fItems)		{ o << sep << "top-level items " << a.fItems << " -> " << b.fItems; sep = ", "; }
		if (a.fStories != b.fStories)	{ o << sep << "stories " << a.fStories << " -> " << b.fStories; sep = ", "; }
		if (a.fChars != b.fChars)		{ o << sep << "characters " << a.fChars << " -> " << b.fChars; sep = ", "; }
		else if (a.fHashed && b.fHashed && a.fHash != b.fHash) { o << sep << "the text (same length, other characters)"; sep = ", "; }
		// INSIDE A SCRIPT THAT RUNS AS ONE UNDO STEP - a sample chosen on the menu, app.doScript(..., UndoModes.ENTIRE_SCRIPT) -
		//  THE OPEN STEP READS BY THE NAME OF THE SCRIPT THAT RAN IN IT LAST: the trial's own, until the outer script ends
		//  and its name stands again (measured 2026-11-14: "One Step" before the trial, "kesTrial" after it, "One Step"
		//  once the script had ended). The same steps under the trial's own name are no difference - nothing of the
		//  document is - and until that day kesTrial threw "could not be rolled back" in every such script: the What-If
		//  Demo, chosen on the menu.
		const bool underOwnName = a.fSeal.fRead && b.fSeal.fRead && a.fSeal.fUndo == b.fSeal.fUndo && a.fSeal.fRedo == b.fSeal.fRedo
			&& a.fSeal.fTopRedo == b.fSeal.fTopRedo && (b.fSeal.fTopUndo == "kesTrial" || b.fSeal.fTopUndo == "KES trial" || b.fSeal.fTopUndo == "KES read");
		if (!SameSeal(a.fSeal, b.fSeal) && !underOwnName)
		{
			std::ostringstream h;
			h << "undo history " << a.fSeal.fUndo << "/" << a.fSeal.fRedo << " -> " << b.fSeal.fUndo << "/" << b.fSeal.fRedo
			  << " (undo/redo steps)";
			const bool onlyShorter = a.fSeal.fRead && b.fSeal.fRead && b.fSeal.fUndo < a.fSeal.fUndo && b.fSeal.fRedo == a.fSeal.fRedo;
			const bool onlyRedo = a.fSeal.fRead && b.fSeal.fRead && a.fSeal.fRedo > 0 && b.fSeal.fRedo == 0 && a.fSeal.fUndo == b.fSeal.fUndo
				&& a.fSeal.fTopUndo == b.fSeal.fTopUndo;
			if (purged && onlyShorter)
				trimmed = h.str();
			else if (onlyRedo)
				redoGone = a.fSeal.fRedoStands ? a.fSeal.fRedo : 0;
			else
			{
				o << sep << h.str();
				sep = ", ";
			}
		}
		if (a.fModified != b.fModified)	{ o << sep << "modified " << (a.fModified ? "yes" : "no") << " -> " << (b.fModified ? "yes" : "no"); }
		return o.str();
	}
}

KESTrial::Before KESTrial::Take()
{
	Before out;
	out.fPurges = KESPurgeWatch::Now();
	long long hashed = 0;
	InterfacePtr<IDocumentList> documents(QueryDocuments());
	for (int32 i = 0; documents != nil && i < documents->GetDocCount() && i < kMostDocuments; ++i)
	{
		IDocument* const doc = documents->GetNthDoc(i);
		if (doc != nil)
			out.fDocs.push_back(Read(doc, hashed));
	}
	return out;
}

void KESTrial::NoteClosing(const std::string& name, const void* db)
{
	if (gOpen && std::find(gAtBegin.begin(), gAtBegin.end(), db) != gAtBegin.end())
		gClosed.push_back(name);
}

bool KESTrial::Step::Begin(std::string& why, const char* stepName)
{
	if (fSeq != nil || gOpen)		// (its own, or another Step's: what is kept while one is open is one step's)
	{
		why = "a trial's step is open already";
		return false;
	}
	// COMMANDS UNDER A SET GLOBAL ERROR END IN PROTECTIVE SHUTDOWN (CmdUtils.h) - so nothing is begun under one.
	if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
	{
		why = "InDesign has an error pending from something before this";
		return false;
	}
	IAbortableCmdSeq* const seq = CmdUtils::BeginAbortableCmdSeq(stepName);
	if (seq == nil)
	{
		why = "InDesign did not begin an abortable step";
		return false;
	}
	fName = stepName;
	PMString name(stepName);
	name.SetTranslatable(kFalse);
	seq->SetName(name);
	fSeq = seq;
	gClosed.clear();
	gSavesRefused = 0;
	gBooksRefused = 0;
	gNumberingsLeft = 0;
	gOpen = true;
	// What the command and text events record from here is the trial's (ThrownAway).
	fCommandMark = KESCommandEvents::Recorded();
	KESTextEvents::TrialBegan();

	// The documents as the step begins.
	fKept.clear();
	gAtBegin.clear();
	InterfacePtr<IDocumentList> documents(QueryDocuments());
	for (int32 i = 0; documents != nil && i < documents->GetDocCount(); ++i)
	{
		IDocument* const doc = documents->GetNthDoc(i);
		IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
		if (db == nil)
			continue;
		Kept k;
		k.fDb = db;
		k.fModified = db->IsModified() != kFalse;
		PMString docName;
		doc->GetName(docName);
		docName.SetTranslatable(kFalse);
		k.fName = docName.GetUTF8String();
		fKept.push_back(k);
		gAtBegin.push_back(db);
	}
	return true;
}

bool KESTrial::StepOpen()
{
	return gOpen;
}

/** A save refused by the open step: counted, and the error set that the script's call fails with. */
static void RefuseTheSave()
{
	++gSavesRefused;
	// kFailure, the code the other refusals of this plug-in's give: ExtendScript reads it as an Error with these words (kCancel,
	//  2, read as a ReferenceError there - "a name was not recognised" - measured 2026-12-16).
	PMString words;
	words.SetUTF8String("kes: a save is refused inside a trial (trial=true, app.kesTrial) or a read (read_python, read_extendscript) - "
						"the step is thrown away, and a file written in it would hold a state that never stood. Save outside it.");
	words.SetTranslatable(kFalse);
	ErrorUtils::PMSetGlobalErrorCode(kFailure, &words);
}

bool KESTrial::RefusesSave(ICommand* cmd)
{
	if (!gOpen || cmd == nil)
		return false;
	const ClassID c = ::GetClass(cmd);
	if (c != kSaveDocCmdBoss && c != kSaveAsDocCmdBoss && c != kSaveACopyCmdBoss)
		return false;
	RefuseTheSave();
	return true;
}

bool KESTrial::RefusesSaveCall()
{
	if (!gOpen)
		return false;
	RefuseTheSave();
	return true;
}

bool KESTrial::RefusesBook(ICommand* cmd)
{
	if (!gOpen || cmd == nil)
		return false;
	const ClassID c = ::GetClass(cmd);
	if (c == kSaveBookCmdBoss || c == kSaveAsBookCmdBoss || c == kSaveACopyBookCmdBoss)
	{
		RefuseTheSave();
		return true;
	}
	if (c == kSetRepaginationCmdBoss)
	{
		// THE FLAG'S TYPE IS IN NO HEADER: read as an IBoolData after a dynamic_cast says it is one (measured in 21.6.1: it
		//  is, false in a new command). Where it is not, the numbering counts as asked for.
		InterfacePtr<IPMUnknown> flag(static_cast<IPMUnknown*>(cmd->QueryInterface(IID_IISTRIGGEREDBYBOOKDOCOBSERVER)));
		const IBoolData* started = nil;
		try
		{
			started = dynamic_cast<const IBoolData*>(flag.get());
		}
		catch (...)
		{
		}
		if (started != nil && started->Get() != kFalse)
		{
			++gNumberingsLeft;
			return true;
		}
	}
	else if (c != kBookSyncCmdBoss && c != kBookUpdateXRefCmdBoss && c != kAddDocToBookCmdBoss && c != kRemoveDocFromBookCmdBoss
			 && c != kMoveDocInBookCmdBoss && c != kReplaceBookContentCmdBoss)
		return false;
	++gBooksRefused;
	PMString words;
	words.SetUTF8String("kes: a book's operation is refused inside a trial or a read - it changes and saves the chapters' files. Nothing "
						"of it was done; run it outside. book.kesCheckReferences() changes nothing, and says what is out of date in the book "
						"and which lines of its contents an update would reword.");
	words.SetTranslatable(kFalse);
	ErrorUtils::PMSetGlobalErrorCode(kFailure, &words);
	return true;
}

std::string KESTrial::TakeRefused(const std::string& runTool)
{
	const bool read = !runTool.empty();
	const int saves = gSavesRefused.exchange(0);
	const int books = gBooksRefused.exchange(0);
	const int left = gNumberingsLeft.exchange(0);
	std::ostringstream o;
	if (saves > 0)
	{
		o << "[!] SAVE REFUSED: " << saves << " save(s) the script asked for (save, save as, save a copy) did not happen - "
		  << (read ? "a read writes nothing to disk" : "nothing is written to disk inside a trial") << ", and the script's call failed there.";
		if (read)
			o << " Save with " << runTool << ".";
		o << "\n";
	}
	if (books > 0)
		o << "[!] BOOK OPERATION REFUSED: " << books << " - InDesign would open, change, save and close the book's chapters, which "
		  << (read ? "a read" : "a trial") << " cannot take back. Run it " << (read ? "with " + runTool : std::string("outside the trial")) << ".\n";
	if (left > 0)
		o << "[i] THE BOOK WAS NOT RENUMBERED in here. Outside a " << (read ? "read" : "trial") << " this change makes InDesign renumber the open "
			 "book by itself: it opens, saves and closes every other chapter.\n";
	return o.str();
}

void KESTrial::Step::PutModifiedBack() const
{
	for (size_t i = 0; i < fKept.size(); ++i)
		if (!fKept[i].fModified && OpenDocumentOf(fKept[i].fDb) != nil)
			fKept[i].fDb->SetModified(kFalse);
}

bool KESTrial::Step::AnyGone(std::vector<std::string>* gone) const
{
	bool any = false;
	for (size_t i = 0; i < fKept.size(); ++i)
	{
		if (OpenDocumentOf(fKept[i].fDb) != nil)
			continue;
		any = true;
		if (gone != nil && std::find(gone->begin(), gone->end(), fKept[i].fName) == gone->end())
			gone->push_back(fKept[i].fName);
	}
	return any;
}

void KESTrial::Step::ThrownAway()
{
	KESCommandEvents::ThrowAwaySince(fCommandMark);
	KESTextEvents::TrialThrownAway();
}

ErrorCode KESTrial::Step::Abort(IAbortableCmdSeq* seq)
{
	KESCommandEvents::Aborting(true);
	KESTextEvents::TrialAborting();		// until ThrownAway: what the rollback tells of is not read as the trial's edit
	const ErrorCode aborted = CmdUtils::AbortCommandSequence(seq);
	KESCommandEvents::Aborting(false);
	return aborted;
}

void KESTrial::Step::Keep()
{
	IAbortableCmdSeq* const seq = fSeq;
	fSeq = nil;			// taken: the destructor has nothing left to close
	gOpen = false;
	gClosed.clear();
	if (seq == nil)
		return;
	(void)CmdUtils::EndCommandSequence(seq);
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	KESTextFocus::Settle(false);		// (a text_focus pin made in the step)
	fKept.clear();
	KESTextEvents::TrialKept();		// what the step did stands: its edits are told as they are
}

KESTrial::Step::~Step()
{
	if (fSeq == nil)
		return;
	// Finish never took it - an exception passed. Closed the safe way, without a report nobody would receive.
	(void)Discard();
}

bool KESTrial::Step::Discard()
{
	IAbortableCmdSeq* const seq = fSeq;
	fSeq = nil;
	gOpen = false;
	if (seq == nil)
		return false;
	const bool aborting = gClosed.empty() && !AnyGone(nil);
	if (aborting)
		(void)Abort(seq);
	else
		CmdUtils::EndCommandSequence(seq);
	gClosed.clear();
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	KESTextFocus::Settle(false);
	if (aborting)
	{
		PutModifiedBack();
		fKept.clear();
		ThrownAway();
	}
	else
	{
		fKept.clear();
		KESTextEvents::TrialKept();
	}
	return aborting;
}

std::string KESTrial::Step::Finish(const Before& was, bool noCommandRan, bool* allBack, bool forScript)
{
	if (allBack != nil)
		*allBack = false;		// true only where every document open before is measured to read as it did
	IAbortableCmdSeq* const seq = fSeq;
	fSeq = nil;			// taken: the destructor has nothing left to close
	gOpen = false;		// and nothing after this is the script's
	std::vector<std::string> gone;
	gone.swap(gClosed);
	const std::vector<Reading>& before = was.fDocs;
	std::ostringstream o;
	o << "\n\n---- TRIAL ----\n";
	// (2026-12-16) What was refused inside it - said first: the script's call failed there.
	o << TakeRefused(std::string());
	if (seq == nil)
		return o.str() + "(no step was open)";

	// The closes the watch told, and - as a second guard, should the watch not stand - a document of before no longer open.
	for (size_t i = 0; i < before.size(); ++i)
		if (OpenDocumentOf(before[i].fDb) == nil && std::find(gone.begin(), gone.end(), before[i].fName) == gone.end())
			gone.push_back(before[i].fName);
	(void)AnyGone(&gone);		// the documents Take did not read, too
	if (!gone.empty())
	{
		// Not aborted: the step can hold changes of a database that is gone (KESTrial.h).
		const ErrorCode ended = CmdUtils::EndCommandSequence(seq);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
		KESTextFocus::Settle(false);
		fKept.clear();
		KESTextEvents::TrialKept();		// what the trial did stands: its edits are told as they are
		o << "[!] NOT ROLLED BACK: a document open before the trial was closed during it (a revert closes and opens again):";
		for (size_t i = 0; i < gone.size(); ++i)
			o << (i > 0 ? ", \"" : " \"") << gone[i] << "\"";
		o << " - an abort reaching into a database that is gone is not known to be safe, so the step was ENDED instead: ";
		// WHAT STANDS DEPENDS ON WHO CALLED (measured 2026-12-12, from ExtendScript and from Python): the tool's trial answers,
		//  and the ended step stands; app.kesTrial fails, and what a scripting method that fails changed InDesign takes back -
		//  the documents still open read as before, their modified flag left set.
		if (forScript)
			o << "as this call fails, InDesign takes back what the function changed in the documents still open - they read as "
				 "before, and stay marked modified - and the closing stands.";
		else
			o << "what the script did stands, as one undo step named \"" << fName << "\" in each document it changed.";
		o << " A trial must leave the documents open that were open before it; one it makes or opens itself it may close.";
		if (ended != kSuccess)
			o << "\n[!] InDesign answered the end with error " << ended << ".";
		return o.str();
	}

	const ErrorCode aborted = Abort(seq);
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);		// cleared only after the abort put the documents back
	KESTextFocus::Settle(false);
	for (size_t i = 0; i < before.size(); ++i)
		if (!before[i].fModified)
			before[i].fDb->SetModified(kFalse);		// an abort leaves the flag set; a document clean before is clean again
	PutModifiedBack();		// and every other document open as the step began
	// The documents open as the step began: one open now and not among them was opened or made inside.
	std::vector<IDataBase*> openAtBegin;
	for (size_t i = 0; i < fKept.size(); ++i)
		openAtBegin.push_back(fKept[i].fDb);
	fKept.clear();
	ThrownAway();

	// THE SAME DOCUMENTS READ AGAIN, IN THE SAME ORDER (2026-12-12): the document list's order, and which twelve stand first
	//  in it, are not relied on - a document read before and not found among the first twelve now would have gone uncompared
	//  under a report that says each reads as it did.
	Before now;
	now.fPurges = KESPurgeWatch::Now();
	{
		long long hashed = 0;
		for (size_t i = 0; i < before.size(); ++i)
		{
			IDocument* const doc = OpenDocumentOf(before[i].fDb);
			if (doc != nil)
				now.fDocs.push_back(Read(doc, hashed));
		}
	}
	const std::vector<Reading>& after = now.fDocs;
	const uint32 purges = KESPurgeWatch::LowMemoryCountBetween(was.fPurges, now.fPurges);
	std::ostringstream wrong;
	std::ostringstream trimmedAll;
	std::ostringstream redoAll;
	for (size_t i = 0; i < before.size(); ++i)
	{
		for (size_t k = 0; k < after.size(); ++k)
		{
			if (after[k].fDb != before[i].fDb)
				continue;
			std::string trimmed;
			int redoGone = 0;
			const std::string d = Differences(before[i], after[k], purges > 0, trimmed, redoGone);
			if (redoGone > 0)
			{
				PMString step(before[i].fSeal.fTopRedo.c_str(), PMString::kTranslateDuringCall);
				redoAll << (redoAll.tellp() > 0 ? ", " : "") << redoGone << " step(s) in \"" << before[i].fName << "\""
						<< (before[i].fSeal.fTopRedo.empty() ? std::string() : std::string(redoGone > 1 ? ", the next of them \"" : ", \"") + step.GetUTF8String().c_str() + "\"");
			}
			if (!d.empty())
				wrong << "\n  \"" << before[i].fName << "\": " << d;
			if (!trimmed.empty())
				trimmedAll << "\n  \"" << before[i].fName << "\": " << trimmed;
		}
	}
	std::ostringstream opened;
	int unread = 0;		// open as the step began, and not among the documents read
	{
		InterfacePtr<IDocumentList> documents(QueryDocuments());
		for (int32 i = 0; documents != nil && i < documents->GetDocCount(); ++i)
		{
			IDocument* const doc = documents->GetNthDoc(i);
			IDataBase* const db = (doc != nil) ? ::GetDataBase(doc) : nil;
			if (db == nil)
				continue;
			bool read = false;
			for (size_t k = 0; k < before.size() && !read; ++k)
				read = (before[k].fDb == db);
			if (read)
				continue;
			if (std::find(openAtBegin.begin(), openAtBegin.end(), db) != openAtBegin.end())
			{
				++unread;
				continue;
			}
			PMString docName;
			doc->GetName(docName);
			docName.SetTranslatable(kFalse);
			opened << (opened.tellp() > 0 ? ", \"" : "\"") << docName.GetUTF8String() << "\"";
		}
	}
	if (allBack != nil)
		*allBack = wrong.str().empty();
	if (!wrong.str().empty())
		o << "[!] NOT AS IT WAS after the rollback:" << wrong.str()
		  << "\nThe abort did not reach these changes (a step the script itself closed inside, or something an abort does not undo).";
	else if (noCommandRan)
		o << "NOTHING TO ROLL BACK: the script ran no command - it only read.";
	else if (before.empty())
		o << "ROLLED BACK: the step was thrown away. No document was open before the trial, so none was compared (an "
			 "application setting the script changed comes back with the step - measured for find/change's).";
	else
		o << "ROLLED BACK: each of the " << before.size() << " document(s) open before reads as it did (pages, top-level items, "
			 "stories, every character, the undo history, the modified flag).";
	if (aborted != kSuccess)
		o << "\n[!] InDesign answered the abort with error " << aborted << ".";
	if (trimmedAll.tellp() > 0)
		o << "\n[i] InDesign purged memory at a LOW-MEMORY level during the trial (" << KESPurgeWatch::LowMemoryBetween(was.fPurges, now.fPurges)
		  << ") - that drops the oldest undo steps of every open document, trial or not; the shorter history is the "
			 "purge's:" << trimmedAll.str();
	if (redoAll.tellp() > 0)
		o << "\n[!] WHAT COULD BE REDONE IS GONE: " << redoAll.str() << " - a change empties a document's redo side, a trial's too, "
			 "and no rollback brings it back.";
	if (opened.tellp() > 0)
		o << "\n[i] opened or made during the trial and still open (opening a document is not undone): " << opened.str();
	if (unread > 0)
		o << "\n[i] " << unread << " more document(s) were open before the trial - " << before.size() << " are read and compared; the "
			 "others went back with the same step and their modified flag was put back, and they were not compared.";
	for (size_t i = 0; i < before.size(); ++i)
		if (!before[i].fHashed)
		{
			o << "\n[i] the text of \"" << before[i].fName << "\" is too long to compare character by character - its length is "
				 "compared.";
			break;
		}
	return o.str();
}

namespace
{
/* The job's value with every object in it (a page item, a list of them) put as null, lists and records walked: what is
   handed back after the step is gone holds no reference into it. A stream goes the same way. */
ScriptData PlainValue(const ScriptData& v)
{
	switch (v.GetType())
	{
		case ScriptData::s_object:
		case ScriptData::s_objectlist:
		case ScriptData::s_stream:
			return ScriptData((IScript*) nil);
		case ScriptData::s_list:
		{
			ScriptListData list, plain;
			if (v.GetList(list) == kSuccess)
				for (size_t i = 0; i < list.size(); ++i)
					plain.push_back(PlainValue(list[i]));
			return ScriptData(plain);
		}
		case ScriptData::s_record:
		{
			ScriptRecordData record, plain;
			if (v.GetRecord(record) == kSuccess)
				for (size_t i = 0; i < record.size(); ++i)
					plain.push_back(ScriptIDValuePair(record[i].Key(), PlainValue(record[i].Value())));
			return ScriptData(plain);
		}
		default:
			return v;
	}
}

/* A TRIAL block's verdict - what went wrong, for the exception's text: its first line, and for "NOT AS IT WAS" the lines
   under it too, which say what differs in which document (2026-11-14: the exception read "NOT AS IT WAS after the
   rollback:" and stopped at the colon - what was not as it was stood on the next line). On one line: an alert shows it. */
std::string Verdict(const std::string& report)
{
	const std::string::size_type at = report.find("[!]");
	if (at == std::string::npos)
		return report;
	std::string::size_type end = report.find('\n', at);
	const std::string::size_type listEnd = report.find("\nThe abort did not reach", at);
	if (listEnd != std::string::npos)
		end = listEnd;
	std::string said = report.substr(at, end == std::string::npos ? std::string::npos : end - at);
	for (std::string::size_type n = said.find('\n'); n != std::string::npos; n = said.find('\n', n))
	{
		std::string::size_type after = n + 1;
		while (after < said.size() && said[after] == ' ')
			++after;
		said.replace(n, after - n, " ");
	}
	return said;
}

/* (2026-11-22, D11 of the two-language run) A Python script's function, run as InDesign calls one back: through the runner of
   the engine it belongs to - the functor's context; that language's engine, runner and manager are one boss - with the
   job's undo name and no alert. Its value comes back on the params' request data, for the params' target (the Python
   runner's InvokeFunction); what its failure said, there too. */
ErrorCode RunPythonFunction(const IScriptCoreFunctor* function, const PMString& undoName, ScriptData& result, PMString& errorString,
							RunScriptParams::UndoMode undoMode = RunScriptParams::kUndoEntireScript)
{
	InterfacePtr<IScriptEngine> engine(function->GetRequestContext().QueryScriptEngine());
	InterfacePtr<IScriptRunner> runner(engine, UseDefaultIID());
	if (runner == nil)
	{
		errorString = PMString("the runner of the Python function's language could not be reached");
		errorString.SetTranslatable(kFalse);
		return kFailure;
	}
	RunScriptParams params(runner);
	params.SetShowErrorAlert(kFalse);
	params.SetUndoMode(undoMode);
	params.SetUndoName(undoName);
	// FOR ITS VALUE (measured after the build, 2026-11-22): called as an event's listener is, its value came back as its
	//  repr() ("[27, 'TR', <Rectangle ...>]") and its failure was kept for the tool's next answer - inside run_python - so
	//  nothing was thrown on and a nested trial, an undo() and a save() inside were not refused.
	ErrorCode ran = kFailure;
	{
		const KESPythonLang::CalledForValue forValue;
		ran = runner->InvokeFunction(function, params);
	}
	InterfacePtr<IScriptRequestData> data(params.QueryScriptRequestData());
	InterfacePtr<IScript> target(params.QueryTarget());
	if (data != nil && target != nil && data->GetNumReturnData(target) > 0)
	{
		const ScriptReturnData returned = data->GetNthReturnData(target, 0);
		if (returned.GetErrorCode() == kSuccess)
			result = returned.GetReturnValue();
		else if (errorString.IsEmpty())
			errorString = returned.GetErrorString();
	}
	if (ran != kSuccess && errorString.IsEmpty() && data != nil)
	{
		InterfacePtr<IScriptError> told(data, UseDefaultIID());
		if (told != nil && told->GetErrorCode() != kSuccess)
			errorString = told->GetErrorString();
	}
	return ran;
}
}	// anonymous namespace

ErrorCode KESTrial::RunForScript(IScriptRequestData* data, const ScriptData& job, ScriptData& outValue, std::string& why)
{
	if (gOpen)
	{
		why = "a trial is running already, and a trial cannot hold another";
		return kFailure;
	}
	if (job.GetType() != ScriptData::s_function && job.GetType() != ScriptData::s_string)
	{
		why = "give a function, or a script's text";
		return kInvalidParameterError;
	}
	// The job is run by ExtendScript's own door below, which takes a function of ExtendScript's or a script's text. A function
	// of a Python script's is its own language's (kKESPythonFunctorBoss): called through that language's runner, inside
	// the same abortable step (RunPythonFunction - 2026-11-22, D11: until then it was refused, and a Python script had no
	// trial at all - run_python's trial= is a tool's argument, which a .py of the Scripts panel cannot have).
	InterfacePtr<IScriptCoreFunctor> pythonFunction;
	if (job.GetType() == ScriptData::s_function)
	{
		InterfacePtr<IScriptCoreFunctor> function(job.QueryFunction());
		if (function != nil && ::GetClass(function) == kKESPythonFunctorBoss)
			pythonFunction.reset(function.forget());
	}
	// The job runs where it was written: a function belongs to the engine of the script that called.
	PMString engine;
	{
		InterfacePtr<IScriptEngine> scriptEngine(data != nil ? data->GetRequestContext().QueryScriptEngine() : nil);
		if (scriptEngine == nil)
		{
			why = "the engine of the script that called could not be found";
			return kFailure;
		}
		engine = scriptEngine->GetName();
	}
	Utils<IExtendScriptUtils> esUtils;
	if (!esUtils.Exists())
	{
		why = "the ExtendScript utilities could not be reached";
		return kFailure;
	}

	const Before before = Take();
	// THE JOB'S COMMANDS ARE NOT THE CALLING SCRIPT'S (2026-11-03, the sweep "would the DOM additions mislead the caller?"):
	//  a job that set a fill and replaced a story's text, rolled back, left the script's answer saying "2 object(s) touched ...
	//  Story in "SW_MARK" by Replace Text, TextFrame "SW_MARK" by Apply Attribute" and "pages touched: p.2" - true of commands
	//  that no longer stand, and read as the script having changed that frame. The command watch and the dirty watch are quiet
	//  while the step is open (KESKeep and the task-start store quiet the same pair); run_extendscript trial=true does not
	//  come here and keeps its report - there it is the point ("what the script WOULD have changed").
	//  WHEN THE STEP IS ENDED INSTEAD OF ABORTED (a document closed inside) these two did not see the job's commands - and
	//   what they would have told does not stand either: this method then fails, and InDesign takes back what a method that
	//   fails changed in the documents still open (measured 2026-12-12 in both languages; their modified flag stays set).
	//   The exception says so in words (Finish, forScript).
	KESCmdWatch::Quiet quietCommands;
	KESOwnWork::Housekeeping housekeeping;
	Step step;
	if (!step.Begin(why))
		return kFailure;

	ScriptRecordData arguments;
	ScriptData result;
	PMString errorString;
	PMString undoName("kesTrial");
	undoName.SetTranslatable(kFalse);
	// ONE ENTIRE_SCRIPT STEP INSIDE THE ABORTABLE ONE, as run_extendscript trial=true runs a script (KESTrial.h: undo()
	//  and redo() are refused inside it, and the abort takes it back with the rest). No alert: an error comes back as text.
	const ErrorCode ran =
		(pythonFunction != nil) ? RunPythonFunction(pythonFunction, undoName, result, errorString) :
		esUtils->RunScriptInEngine(engine, job, arguments, result, errorString,
									 kFalse /*showErrorAlert*/, kFalse /*invokeDebugger*/,
									 RunScriptParams::kUndoEntireScript, undoName);
	// The references let go before the abort (RunForScript's comment in the header).
	ScriptData plain = PlainValue(result);
	result = ScriptData();

	bool allBack = false;
	const std::string report = step.Finish(before, false, &allBack, true /*forScript*/);
	if (!allBack)
	{
		why = "the trial could not be rolled back: " + Verdict(report);
		return kFailure;
	}
	if (ran != kSuccess || !errorString.IsEmpty())
	{
		errorString.SetTranslatable(kFalse);
		std::ostringstream o;
		o << "the job threw (its changes were thrown away all the same): ";
		if (errorString.IsEmpty())
			o << "error " << ran;
		else
		{
			// The job's own words, without the engine's "Uncaught JavaScript exception: " before them (2026-11-03, the DOM
			// dogfood: a catch read e.message as that prefix and then "stop here", the words the job threw).
			std::string said = errorString.GetUTF8String().c_str();
			const std::string engineSays = "Uncaught JavaScript exception: ";
			if (said.compare(0, engineSays.size(), engineSays) == 0)
				said.erase(0, engineSays.size());
			o << said;
		}
		why = o.str();
		return kFailure;
	}
	outValue = plain;
	return kSuccess;
}

ErrorCode KESTrial::RunPlain(IScriptRequestData* data, const ScriptData& job, const PMString& undoName, ScriptData& outValue,
								 std::string& why)
{
	if (job.GetType() != ScriptData::s_function && job.GetType() != ScriptData::s_string)
	{
		why = "give a function, or a script's text";
		return kInvalidParameterError;
	}
	// As RunForScript: a Python script's function is its own language's to call.
	InterfacePtr<IScriptCoreFunctor> pythonFunction;
	if (job.GetType() == ScriptData::s_function)
	{
		InterfacePtr<IScriptCoreFunctor> function(job.QueryFunction());
		if (function != nil && ::GetClass(function) == kKESPythonFunctorBoss)
			pythonFunction.reset(function.forget());
	}
	PMString engine;
	{
		InterfacePtr<IScriptEngine> scriptEngine(data != nil ? data->GetRequestContext().QueryScriptEngine() : nil);
		if (scriptEngine == nil)
		{
			why = "the engine of the script that called could not be found";
			return kFailure;
		}
		engine = scriptEngine->GetName();
	}
	Utils<IExtendScriptUtils> esUtils;
	if (!esUtils.Exists())
	{
		why = "the ExtendScript utilities could not be reached";
		return kFailure;
	}
	ScriptRecordData arguments;
	ScriptData result;
	PMString errorString;
	// ONE STEP (KESTrial.h says what the calling script's own undo did, and why the FAST entire-script mode).
	const ErrorCode ran =
		(pythonFunction != nil) ? RunPythonFunction(pythonFunction, undoName, result, errorString, RunScriptParams::kFastUndoEntireScript) :
		esUtils->RunScriptInEngine(engine, job, arguments, result, errorString, kFalse /*showErrorAlert*/, kFalse /*invokeDebugger*/,
								   RunScriptParams::kFastUndoEntireScript, undoName);
	if (ran != kSuccess || !errorString.IsEmpty())
	{
		errorString.SetTranslatable(kFalse);
		std::string said = errorString.GetUTF8String().c_str();
		const std::string engineSays = "Uncaught JavaScript exception: ";
		if (said.compare(0, engineSays.size(), engineSays) == 0)
			said.erase(0, engineSays.size());
		if (said.empty())
		{
			std::ostringstream o;
			o << "the function failed: error " << ran;
			said = o.str();
		}
		why = said;
		// kFailure, as RunForScript: handed the engine's own code, ExtendScript threw the words as a bare string (measured
		// 2026-11-28: typeof e "string", e.message undefined).
		return kFailure;
	}
	outValue = result;
	return kSuccess;
}

// End, KESTrial.cpp.
