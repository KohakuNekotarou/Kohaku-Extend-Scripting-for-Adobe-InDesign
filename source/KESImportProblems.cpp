//========================================================================================
//
//  KESImportProblems.cpp - what InDesign skipped reading an IDML or a snippet (2026-12-17). See the header.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IINXManager.h"
#include "IINXImportValidation.h"	// what kind of snippet a file holds (KindOf)
#include "IINXErrorHandler.h"
#include "IINXInfo.h"
#include "IFileStreamData.h"
#include "IScript.h"
#include "IScriptRequestData.h"
#include "ScriptReturnData.h"
#include "ScriptInfo.h"
#include "ScriptData.h"
#include "ICommand.h"
#include "IDocFileHandler.h"
#include "IDocument.h"
#include "IDocumentCommands.h"
#include "IDocumentUtils.h"
#include "INewDocCmdData.h"
#include "IOpenFileCmdData.h"
#include "IPMStream.h"
#include "IRecentFileListFacade.h"
#include "ICallbackTimer.h"
#include "IIdleTask.h"				// kEndOfTime - what a timer's callback returns
#include "ISession.h"
#include "ISnippetImport.h"
#include "ISpreadList.h"
#include "IStoryUserAccess.h"		// the story an InCopy file is read into
#include "IStringData.h"
#include "IXMLReferenceData.h"		// the XML element a refused attribute was for
#include "IIDXMLElement.h"
#include "IUIDData.h"
#include "IDOMElement.h"
#include "CmdUtils.h"
#include "CPMUnknown.h"
#include "CreateObject.h"
#include "ErrorUtils.h"
#include "FileUtils.h"
#include "IDThreadingPrimitives.h"	// IDThreading::IsMainThreadDomain
#include "PMPageSize.h"
#include "StreamUtil.h"
#include "UIDList.h"
#include "Utils.h"
#include "ShuksanID.h"				// kCallbackTimerBoss / IID_ICALLBACKTIMER
#include "SnippetID.h"				// kSnippetImportValidationBoss
#include "SnippetStringDefs.h"		// kPageItemSnippetType
// The error codes IINXErrorHandler.h says are no problem:
#include "ScriptingID.h"
#include "TablesID.h"
#include "TextID.h"
#include "GenericID.h"
#include "CJKID.h"
#include "XMLID.h"					// kXMLAttributeAlreadyExistsErr
#include "XMLReference.h"

#include <algorithm>
#include <deque>
#include <mutex>
#include <vector>

#include "KESID.h"
#include "KESScriptingDefs.h"
#include "KESImportProblems.h"
#include "KESScriptFile.h"		// Given / HarmlessToo / Lines - the arguments and the answer app.kesValidateFile shares
#include "KESAppLabel.h"
#include "KESCommandEvents.h"	// AtTheTop / Quitting - when the person's warning may be shown
#include "IKESUiReader.h"		// ShowImportProblems - the person's warning is the UI half's
#include "CAlert.h"					// GetShowAlerts - whether InDesign shows alerts where the reading ran (read, never shown here)
#include "KESCmdWatch.h"			// AnyScriptRunning - a warning waits for a script's end however long it runs
#include "KESDocWatch.h"			// Quiet - the check's own documents are not counted, nor reported, as opened and closed
#include "KESCaller.h"			// CallsOnMainThread - and for a call of the caller's
#include "KESHost.h"			// Get - the warning names a menu only where the plug-in that has it is

namespace
{
/** Why a line is harmless (2026-12-18): kept apart and marked, said only when asked for - app.kesImportMessages,
	app.kesCheckFile(file, true), the person's warning with app.kesImportAlertHarmless. Nothing the reader says is thrown away. */
enum Harmless
{
	kNotHarmless = 0,	///< a problem: reported
	kInDesignsOwn,		///< what InDesign's own export writes and its own reading refuses, the object reading back as it was written
	kRetired,			///< a setting InDesign no longer has: its export writes it, its reading refuses it, no menu or script reaches it
	kNoProblemCode		///< an error IINXErrorHandler.h lists as no problem (NoProblem)
};

/** One import session: what was read (the file, when the stream names one) and the lines, each said once with how many
	times it came. */
struct Line
{
	std::string	fText;
	int32		fTimes = 1;
	Harmless	fWhy = kNotHarmless;
};

struct Session
{
	uint32				fSeq = 0;
	std::string			fWhat;			///< the file's path; "" when the stream named no file (an IDML package, a library item)
	std::vector<Line>	fLines;			///< the problems
	size_t				fLeftOut = 0;	///< different problem lines past kLinesKept
	std::vector<Line>	fHarmless;		///< the harmless lines (2026-12-18), each with its reason
	size_t				fHarmlessLeftOut = 0;
	bool				fTold = false;	///< said at the end of an answer (TakeNotice)
	bool				fAlerted = false;	///< a warning was booked for it (2026-12-18) - the answer says one will stand
};

const size_t kLinesKept = 200;		// a session's different lines of each kind - problems, harmless; more are counted
const size_t kSessionsKept = 20;	// the sessions with lines, kept for TakeNotice

/** What the handlers hand on - from any thread (the INX manager makes handlers for other threads' imports too), so under
	gMutex. */
std::mutex			gMutex;
std::deque<Session>	gSessions;		///< those with lines, the newest last
Session				gLast;			///< the last import, with lines or none - app.kesImportProblems
bool				gHaveLast = false;
uint32				gSeq = 0;

/** app.kesCheckFile's own reading - main thread only: while it is > 0 a session that ends on the main thread is the check's,
	not the person's, and is gathered into gCheckSession: one reading of a file is more than one session (an IDML opened: one
	that says InDesign's own four retired margins alone, then the package's - measured 2026-12-19), and the check answers them
	as one list, each line once. */
int32		gCheckDepth = 0;
Session*	gCheckSession = nil;

/** The creator found installed before ours - every handler of ours makes one of it and passes each call on. */
IINXManager::CreateINXErrorHandler	gPrevious = nil;
bool								gInstalled = false;

std::string Utf8(const WideString& w)
{
	return PMString(w).GetUTF8String();
}

std::string ElementName(const ScriptID& id)
{
	Utils<IINXInfo> info;
	if (!info.Exists())
		return "an element";
	const std::string name = Utf8(info->GetElementName(id));
	return name.empty() ? std::string("an element") : name;
}

/** Words on one line: the XML parser's are several ("No element found.", an empty line, "Line: 56, Column: 3"), and a line
	of the answer is one line. */
std::string OneLine(const std::string& words)
{
	std::string out;
	bool gap = false;
	for (size_t i = 0; i < words.size(); ++i)
	{
		const char c = words[i];
		if (c == '\r' || c == '\n' || c == '\t' || c == ' ')
		{
			gap = !out.empty();
			continue;
		}
		if (gap)
			out += ' ';
		gap = false;
		out += c;
	}
	return out;
}

std::string ErrorText(ErrorCode code, const PMString& said)
{
	std::string text = OneLine(said.GetUTF8String());
	if (!text.empty())
		return text + " (InDesign error " + std::to_string(code) + ")";
	return "InDesign error " + std::to_string(code);
}

/** IINXErrorHandler.h: "Following error codes are not considered as problem". */
bool NoProblem(ErrorCode code)
{
	switch (code)
	{
		case kPropertyNotApplicableError:
		case kCellStyleAttributeNotDefinedError:
		case kTableStyleAttributeNotDefinedError:
		case kInvalidRequestForRootStyleError:
		case kGraphicAttrNotSupportedError:
		case kImageInfoNotAvailableError:
		case kObsoleteScriptingRequestError:
		case kReadOnlyPropertyError:
		case kGraphicAttrMixedSelectionError:
		case kDefaultKinsokuReadOnlyError:
		case kDefaultMojikumiReadOnlyError:
			return true;
		default:
			return false;
	}
}

/* What InDesign's own export writes and its own reading refuses - not something an edit broke, so kept apart as harmless.
   Measured 2026-12-17 on InDesign 21.6.1 (English), once this plug-in's enumerator names no longer clashed with InDesign's
   (KESScriptingDefs.h - "Default" refused by seven properties and "Unknown" by two had been that clash, not InDesign), and
   again 2026-12-18 with values that are not the defaults (set in a document, or written into an IDML by hand, read back and
   exported again):
   - TextFrameFootnoteOptionsObject (in a document, an object style): its four values are written on TextFramePreference too,
     and read from there - a frame's, an object style's and the document's own came back as they were set.
   - Section AlternateLayout, empty: refused as a duplicate; two alternate layouts and five sections came back the same.
   - Tint ColorOverride "Normal" (a tint of [Black] or of [Registration]): the tint and what it colours came back the same.
   - Retired (kRetired): LayoutAdjustmentPreference in a document, and HTMLExportPreference's four margins. A value that is not
     the default is lost, but InDesign has no menu or script name for either: Layout Adjustment gave way to Adjust Layout
     (AdjustLayoutPreference, read), and the only "Page Margin" of the export dialogs is EPUB's (EPubExportPreference, read).
   - Ink (2026-12-23): an InCopy story is written with the ink of every spot colour of its document, and without the colours it
     does not use - and an ink without its colour cannot be made (30477). A spot colour the story uses came with its ink's own
     density, angle, frequency and type.
   - XMLAttribute (2026-12-23): an element's attributes are written twice in a snippet, in its story and in the backing story,
     and the second is refused (49108). Harmless while both say the same (AttributeTaken); where they do not, the first is kept.
   NOT HARMLESS, SO NOT HERE: a Japanese edition's Q and Ha units. An English edition has neither (its DOM refuses
   MeasurementUnits.Q and .HA), so the setting is lost - reported, with a note (UnitThisEditionLacks).
   Matched on IDML's own names and the value given - never on the message, which is in the edition's language. */
Harmless InDesignsOwnElement(const std::string& element, const std::string& parent)
{
	if (element == "TextFrameFootnoteOptionsObject")
		return kInDesignsOwn;
	if (element == "LayoutAdjustmentPreference" && parent == "Document")
		return kRetired;
	return kNotHarmless;
}

Harmless InDesignsOwnProperty(const std::string& property, const std::string& element)
{
	if (element == "HTMLExportPreference"
		&& (property == "LeftMargin" || property == "RightMargin" || property == "TopMargin" || property == "BottomMargin"))
		return kRetired;
	return kNotHarmless;
}

bool InDesignsOwnValue(const std::string& property, const std::string& element, const std::string& value)
{
	// A second section's alternate layout, written empty ("$ID/"): refused as a duplicate, the section as it was.
	if (element == "Section" && property == "AlternateLayout" && (value.empty() || value == "$ID/"))
		return true;
	// A tint of [Black] or of [Registration]: written with ColorOverride "Normal", which reading refuses for such a tint (30477,
	//  "Expected ColorOverride enumerator, but received Normal"). A colour, and a tint of any other swatch, take the same value -
	//  the name is read right - and the tint reads back as it was written: exported again, the same element.
	return element == "Tint" && property == "ColorOverride" && value == "Normal";
}

/** A Japanese edition's unit (Q, Ha) given to a ...MeasurementUnits property and refused: an English edition has neither, so
	the file's setting is lost - a problem, and this says why. */
bool UnitThisEditionLacks(const std::string& property, const std::string& value)
{
	const std::string units = "MeasurementUnits";
	return (value == "Ha" || value == "Q") && property.size() > units.size()
		   && property.compare(property.size() - units.size(), units.size(), units) == 0;
}

/** The value a refused put gave, in IDML's own words - text as it is, an enumeration by its IDML name - from the request's
	own data, or from its properties record. */
std::string GivenText(const IScriptRequestData* request, const ScriptID& property)
{
	ScriptData given;
	if (request->ExtractRequestData(property, given) != kSuccess)
	{
		ScriptData all;
		ScriptRecordData record;
		if (request->ExtractRequestData(p_Properties, all) != kSuccess || all.GetRecord(record) != kSuccess)
			return std::string();
		for (size_t i = 0; i < record.size(); ++i)
			if (record[i].Key() == property)
				given = record[i].Value();
	}
	PMString text;
	if (given.GetType() == ScriptData::s_string && given.GetPMString(text) == kSuccess)
		return text.GetUTF8String();
	ScriptID value;
	Utils<IINXInfo> info;
	if (given.GetType() == ScriptData::s_enumeration && given.GetEnumeration(&value) == kSuccess && info.Exists())
		return Utf8(info->GetEnumValueName(value));
	return std::string();
}

/** An attribute refused as one its XML element has already: true when the element has it with the value given; when it has
	another, `note` says which was kept. */
bool AttributeTaken(const IScript* element, const IScriptRequestData* request, std::string& note)
{
	const std::string name = GivenText(request, p_Name);
	const std::string value = GivenText(request, p_Value);
	InterfacePtr<IXMLReferenceData> where(element, UseDefaultIID());
	InterfacePtr<IIDXMLElement> xml(where != nil ? where->GetReference().Instantiate() : nil);
	PMString nameText;
	nameText.SetUTF8String(name);
	const WideString asked(nameText);
	if (name.empty() || xml == nil || !xml->HasAttribute(asked))
		return false;
	const std::string kept = Utf8(xml->GetAttributeValue(asked));
	if (kept == value)
		return true;
	note = " - the element has \"" + name + "\" already, as \"" + kept + "\": the \"" + value + "\" given again is not in the document";
	return false;
}

size_t Count(const Session& s)
{
	size_t n = s.fLeftOut;
	for (size_t i = 0; i < s.fLines.size(); ++i)
		n += static_cast<size_t>(s.fLines[i].fTimes);
	return n;
}

std::string LineSaid(const Line& line)
{
	return line.fTimes > 1 ? line.fText + " (" + std::to_string(line.fTimes) + " times)" : line.fText;
}

size_t CountHarmless(const Session& s)
{
	size_t n = s.fHarmlessLeftOut;
	for (size_t i = 0; i < s.fHarmless.size(); ++i)
		n += static_cast<size_t>(s.fHarmless[i].fTimes);
	return n;
}

/** A harmless line as a script reads it: the line, and why it is harmless. */
std::string HarmlessSaid(const Line& line)
{
	const char* why = " [harmless: InDesign's own - its own export writes this and its own reading refuses it]";
	if (line.fWhy == kNoProblemCode)
		why = " [harmless: an error InDesign's SDK counts as no problem]";
	else if (line.fWhy == kRetired)
		why = " [harmless: a setting InDesign no longer has - its own export writes it, no menu or script reaches it]";
	return LineSaid(line) + why;
}

/** The problems' lines (app.kesImportProblems), and - harmlessToo - then the harmless ones, marked (app.kesImportMessages). */
void Said(const Session& s, bool harmlessToo, std::vector<std::string>& lines)
{
	for (size_t i = 0; i < s.fLines.size(); ++i)
		lines.push_back(LineSaid(s.fLines[i]));
	if (s.fLeftOut > 0)
		lines.push_back("and " + std::to_string(s.fLeftOut) + " more lines");
	if (!harmlessToo)
		return;
	for (size_t i = 0; i < s.fHarmless.size(); ++i)
		lines.push_back(HarmlessSaid(s.fHarmless[i]));
	if (s.fHarmlessLeftOut > 0)
		lines.push_back("and " + std::to_string(s.fHarmlessLeftOut) + " more harmless lines");
}

/** One session's lines taken into another's, the same line once with its times added - a check's sessions made one. */
void TakeIn(std::vector<Line>& all, size_t& leftOut, const std::vector<Line>& more, size_t moreLeftOut)
{
	leftOut += moreLeftOut;
	for (size_t i = 0; i < more.size(); ++i)
	{
		size_t at = 0;
		while (at < all.size() && all[at].fText != more[i].fText)
			++at;
		if (at < all.size())
			all[at].fTimes += more[i].fTimes;
		else if (all.size() < kLinesKept)
			all.push_back(more[i]);
		else
			++leftOut;
	}
}

std::string WhatSaid(const Session& s)
{
	if (!s.fWhat.empty())
		return "\"" + s.fWhat + "\"";
	return "an IDML or a snippet with no file of its own (an IDML being opened, or a library item)";
}

/** The person's warning, waiting for InDesign to be at the top of its event loop: asked for in the middle of the command that
	read, shown by the UI half when no call, dialog, menu, drag, progress bar or script holds InDesign (KESCommandEvents::AtTheTop -
	public means; ICommandProcessor's own "is a command running" is for internal use only). Main thread. */
std::string		gAlertText;
ICallbackTimer*	gAlertTimer = nil;
int32			gAlertTries = 0;
const uint32	kAlertAgainMs = 250;
const int32		kAlertTriesMost = 2400;		// ten minutes of something else holding InDesign (a dialog, a menu): then it is let go - the
										// lines stay in app.kesImportProblems. (A minute until 2026-12-18: a dialog the reading
										// itself brings - missing fonts - may stand longer while its person is away.)

uint32 AlertFired(void* /*refPtr*/);

/** A script, or a call of the door's, still running - what the warning waits for without counting. Main thread. */
bool StillRunning()
{
	if (KESCmdWatch::AnyScriptRunning())
		return true;
	if (KESCaller::CallsOnMainThread() > 0)
		return true;
	return false;
}

void BookAlert(uint32 ms)
{
	if (gAlertTimer != nil)
		return;
	gAlertTimer = static_cast<ICallbackTimer*>(::CreateObject(kCallbackTimerBoss, IID_ICALLBACKTIMER));
	if (gAlertTimer != nil)
		gAlertTimer->StartTimer(AlertFired, ms, nil);
}

/** RETURNS kEndOfTime, ALWAYS (memory icallbacktimer). */
uint32 AlertFired(void* /*refPtr*/)
{
	ICallbackTimer* const fired = gAlertTimer;
	gAlertTimer = nil;
	if (fired != nil)
		fired->Release();
	try
	{
		if (gAlertText.empty() || KESCommandEvents::Quitting())
			gAlertText.clear();
		else if (!KESCommandEvents::AtTheTop())
		{
			// A script or a call of the door's still running is not counted: the answer said a warning stands once it ends
			//  (TakeNotice), and a long script is no reason to let it go.
			if (StillRunning() || ++gAlertTries < kAlertTriesMost)
				BookAlert(kAlertAgainMs);
			else
				gAlertText.clear();
		}
		else
		{
			const std::string text = gAlertText;
			gAlertText.clear();
			InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
			if (ui != nil)
				ui->ShowImportProblems(text);
		}
	}
	catch (...)
	{
		// Nothing may leave a callback of InDesign's idle loop.
	}
	return IIdleTask::kEndOfTime;
}

/** Whether a reading brings a warning: on (app.kesImportAlert), something to say - a problem, or a harmless line while
	app.kesImportAlertHarmless is on - and alerts shown where it ran. Main thread, during the reading.
	(2026-12-18) A SCRIPT'S READING AND A CALL'S OF THE DOOR'S TOO, as InDesign's own warnings come: the person sees what was
	 skipped, and the AI that read it reads the warning and answers it (answer_modal_dialog) - the answer's [!] line says one
	 stands. A script that wants none says so as it does for InDesign's own, userInteractionLevel NEVER_INTERACT: ActiveScriptState
	 sets CAlert's flag from the running script's level around each of its requests (KESUIUiReader's ScriptRequestBegins does
	 the same for Python's), so the flag read here, inside the request that read, is that script's. (From 2026-12-17 to 12-18 no
	 warning came under any script or call of the door's: the answer's line alone told the AI, and nothing told the person.)
	 app.kesCheckFile's reading never comes here - Ended gives its lines to the check. */
bool AlertWanted(const Session& s)
{
	if (KESAppLabel::Read(KESImportProblems::kAlertLabel) == "off")
		return false;
	if (s.fLines.empty()
		&& !(KESAppLabel::Read(KESImportProblems::kAlertHarmlessLabel) == "on" && CountHarmless(s) > 0))
		return false;
	return CAlert::GetShowAlerts() != kFalse;
}

/** The person's warning for a reading AlertWanted said yes to. Main thread. Shown later, at the top of the event loop
	(AlertFired) - never in the middle of the command that read. */
void BookAlertFor(const Session& s)
{
	const bool harmlessToo = (KESAppLabel::Read(KESImportProblems::kAlertHarmlessLabel) == "on");
	const size_t harmless = CountHarmless(s);
	std::string text;
	if (!s.fLines.empty())
	{
		text = "InDesign skipped " + std::to_string(Count(s)) + (Count(s) == 1 ? " thing" : " things") + " reading "
			   + WhatSaid(s) + ":\n";
		const size_t shown = std::min<size_t>(s.fLines.size(), 8);
		for (size_t i = 0; i < shown; ++i)
			text += "\n- " + LineSaid(s.fLines[i]);
		if (s.fLines.size() > shown || s.fLeftOut > 0)
			text += "\n- and " + std::to_string(s.fLines.size() - shown + s.fLeftOut) + " more";
	}
	else
		text = "InDesign skipped nothing that matters reading " + WhatSaid(s) + ".";
	const char* const harmlessIs = "what InDesign's own export writes and its own reading refuses (the object reads back as it was "
								   "written, or the setting is one InDesign no longer has), or an error InDesign's SDK counts as no problem";
	if (harmlessToo && harmless > 0)
	{
		text += "\n\nHarmless, " + std::to_string(harmless) + (harmless == 1 ? " line - " : " lines - ") + harmlessIs + ":\n";
		const size_t shown = std::min<size_t>(s.fHarmless.size(), 8);
		for (size_t i = 0; i < shown; ++i)
			text += "\n- " + LineSaid(s.fHarmless[i])
					+ (s.fHarmless[i].fWhy == kNoProblemCode ? " (no problem, by InDesign's SDK)"
					   : s.fHarmless[i].fWhy == kRetired ? " (no longer in InDesign)" : " (InDesign's own)");
		if (s.fHarmless.size() > shown || s.fHarmlessLeftOut > 0)
			text += "\n- and " + std::to_string(s.fHarmless.size() - shown + s.fHarmlessLeftOut) + " more";
	}
	text += "\n\n";
	if (!s.fLines.empty())
		text += "What was skipped is not in the document. ";
	if (!harmlessToo && harmless > 0)
		text += std::to_string(harmless) + (harmless == 1 ? " harmless line is" : " harmless lines are") + " not listed - "
				+ harmlessIs + ". ";
	text += "A script reads the lines in app.kesImportProblems, and the harmless ones too in app.kesImportMessages; one at "
			"userInteractionLevel NEVER_INTERACT raises no such warning. ";
	text += (KESHost::Get() != nullptr)
				? "KMCP > Preferences turns this warning off, or has it list the harmless lines too."
				: "app.kesImportAlert = false turns this warning off; app.kesImportAlertHarmless = true has it list the harmless lines too.";
	gAlertText += (gAlertText.empty() ? "" : "\n\n") + text;
	gAlertTries = 0;
	BookAlert(0);
}

/** A session ended: the check's (main thread, during app.kesCheckFile - gathered with the check's others), else kept, and a warning booked when one is wanted
	(AlertWanted - asked before the session is kept, so the answer's line can say it). */
void Ended(Session& s)
{
	const bool mainThread = IDThreading::IsMainThreadDomain();
	if (mainThread && gCheckDepth > 0 && gCheckSession != nil)
	{
		TakeIn(gCheckSession->fLines, gCheckSession->fLeftOut, s.fLines, s.fLeftOut);
		TakeIn(gCheckSession->fHarmless, gCheckSession->fHarmlessLeftOut, s.fHarmless, s.fHarmlessLeftOut);
		return;
	}
	if (mainThread && (!s.fLines.empty() || !s.fHarmless.empty()))
		s.fAlerted = AlertWanted(s);
	{
		std::lock_guard<std::mutex> lock(gMutex);
		s.fSeq = ++gSeq;
		gLast = s;
		gHaveLast = true;
		if (!s.fLines.empty())
		{
			gSessions.push_back(s);
			while (gSessions.size() > kSessionsKept)
				gSessions.pop_front();
		}
	}
	if (s.fAlerted)
		BookAlertFor(s);
}

}	// anonymous namespace


//========================================================================================
// The handler - the INX manager makes one for each reading (and keeps one for the main thread), and releases it.
//========================================================================================

class KESINXErrorHandler : public CPMUnknown<IINXErrorHandler>
{
public:
	KESINXErrorHandler(IPMUnknown* boss)
		: CPMUnknown<IINXErrorHandler>(boss), fNext(gPrevious != nil ? gPrevious() : nil) {}
	virtual ~KESINXErrorHandler()
	{
		if (fNext != nil)
			fNext->Release();
	}

	virtual void ResetINXErrorStatus()
	{
		if (fNext != nil)
			fNext->ResetINXErrorStatus();
	}
	virtual IINXErrorHandler::INXErrorStatus GetINXErrorStatus() const
	{
		return fNext != nil ? fNext->GetINXErrorStatus() : kINXContinue;	// this one never stops a reading
	}
	virtual void BeginExport(const IPMStream* stream, const IDOMElement::ElementList& roots)
	{
		if (fNext != nil)
			fNext->BeginExport(stream, roots);
	}
	virtual void EndExport()
	{
		if (fNext != nil)
			fNext->EndExport();
	}
	virtual void BeginImport(const IPMStream* stream);
	virtual void EndImport();
	virtual void UnknownElement(const ScriptID& parent, const WideString& elem);
	virtual void UnknownProperty(const ScriptID& parent, const WideString& prop);
	virtual void UnresolvedReference(const WideString& selfID);
	virtual void ParserError(ErrorCode err, const PMString& errorStr);
	virtual void ScriptingError(const IScript* script, const IScriptRequestData* request, const ScriptReturnData& returnData);

private:
	void Add(const std::string& text, Harmless why = kNotHarmless);
	void Finish();

	IINXErrorHandler*	fNext;
	bool				fOpen = false;
	Session				fSession;
};

CREATE_PMINTERFACE(KESINXErrorHandler, kKESINXErrorHandlerImpl)

void KESINXErrorHandler::Add(const std::string& text, Harmless why)
{
	if (!fOpen)
		return;		// an export's, or before any import began
	std::vector<Line>& lines = (why == kNotHarmless) ? fSession.fLines : fSession.fHarmless;
	for (size_t i = 0; i < lines.size(); ++i)
		if (lines[i].fText == text)
		{
			++lines[i].fTimes;
			return;
		}
	if (lines.size() >= kLinesKept)
	{
		++(why == kNotHarmless ? fSession.fLeftOut : fSession.fHarmlessLeftOut);
		return;
	}
	Line line;
	line.fText = text;
	line.fWhy = why;
	lines.push_back(line);
}

void KESINXErrorHandler::Finish()
{
	if (!fOpen)
		return;
	fOpen = false;
	Session ended = fSession;
	fSession = Session();
	Ended(ended);
}

void KESINXErrorHandler::BeginImport(const IPMStream* stream)
{
	if (fNext != nil)
		fNext->BeginImport(stream);
	Finish();	// one that never heard its end is kept as it stands - a reading that failed may not say EndImport
	fOpen = true;
	InterfacePtr<IFileStreamData> fileData(const_cast<IPMStream*>(stream), IID_IFILESTREAMDATA);
	if (fileData != nil)
		fSession.fWhat = FileUtils::SysFileToPMString(fileData->GetSysFile()).GetUTF8String();
}

void KESINXErrorHandler::EndImport()
{
	if (fNext != nil)
		fNext->EndImport();
	Finish();
}

void KESINXErrorHandler::UnknownElement(const ScriptID& parent, const WideString& elem)
{
	if (fNext != nil)
		fNext->UnknownElement(parent, elem);
	if (fOpen)
		Add("unknown element \"" + Utf8(elem) + "\" in " + ElementName(parent),
			InDesignsOwnElement(Utf8(elem), ElementName(parent)));
}

void KESINXErrorHandler::UnknownProperty(const ScriptID& parent, const WideString& prop)
{
	if (fNext != nil)
		fNext->UnknownProperty(parent, prop);
	if (fOpen)
		Add("unknown property \"" + Utf8(prop) + "\" on " + ElementName(parent),
			InDesignsOwnProperty(Utf8(prop), ElementName(parent)));
}

void KESINXErrorHandler::UnresolvedReference(const WideString& selfID)
{
	if (fNext != nil)
		fNext->UnresolvedReference(selfID);
	if (fOpen)
		Add("unresolved reference \"" + Utf8(selfID) + "\" - nothing read has that Self");
}

void KESINXErrorHandler::ParserError(ErrorCode err, const PMString& errorStr)
{
	if (fNext != nil)
		fNext->ParserError(err, errorStr);
	if (fOpen)
		Add("XML not read: " + ErrorText(err, errorStr));
}

/** The official sample's reading (SDKINXErrorHandler::ScriptingError), in the DOM's words. */
void KESINXErrorHandler::ScriptingError(const IScript* script, const IScriptRequestData* request,
										   const ScriptReturnData& returnData)
{
	if (fNext != nil)
		fNext->ScriptingError(script, request, returnData);
	if (!fOpen || request == nil)
		return;
	const ErrorCode code = returnData.GetErrorCode();
	Harmless why = NoProblem(code) ? kNoProblemCode : kNotHarmless;

	const ScriptInfo::ObjectScriptElement* const target = request->GetTargetInfo();
	std::string note;	// what a refused value means for the document, when that is known (UnitThisEditionLacks)
	if (why == kNotHarmless && request->GetRequestType() == IScriptRequestData::kPutPropertyRequest && target != nil)
	{
		Utils<IINXInfo> info;
		if (info.Exists())
		{
			const std::string idmlName = Utf8(info->GetPropertyName(target->GetScriptID(), returnData.GetRequestID()));
			const std::string given = GivenText(request, returnData.GetRequestID());
			if (InDesignsOwnValue(idmlName, ElementName(target->GetScriptID()), given))
				why = kInDesignsOwn;
			else if (UnitThisEditionLacks(idmlName, given))
				note = " - this edition of InDesign has no " + given + " unit, so the file's setting is lost";
		}
	}

	if (why == kNotHarmless && request->GetRequestType() == IScriptRequestData::kMethodRequest && returnData.GetRequestID() == e_Create
		&& target != nil)
	{
		const std::string made = ElementName(target->GetScriptID());
		if ((made == "Ink" && code == kInvalidParameterError)
			|| (made == "XMLAttribute" && code == kXMLAttributeAlreadyExistsErr && AttributeTaken(script, request, note)))
			why = kInDesignsOwn;
	}

	const std::string error = ErrorText(code, returnData.GetErrorString());
	const ScriptInfo::ScriptElement* const asked = request->GetRequestInfo();
	const std::string targetName = target != nil ? std::string(target->GetName().GetUTF8String()) : std::string("an object");
	const std::string askedName = asked != nil ? std::string(asked->GetName().GetUTF8String()) : std::string("a request");
	switch (request->GetRequestType())
	{
		case IScriptRequestData::kGetObjectRequest:
			Add("could not find " + askedName + " in " + targetName, why);
			break;
		case IScriptRequestData::kMethodRequest:
			if (returnData.GetRequestID() == e_Create)
			{
				std::string parent = "its parent";
				if (script != nil)
				{
					const ScriptInfo::ObjectScriptElement* const info = script->GetObjectInfo(request->GetRequestContext());
					if (info != nil)
						parent = info->GetName().GetUTF8String();
				}
				Add("could not create " + targetName + " in " + parent + ": " + error + note, why);
			}
			else
				Add(askedName + " on " + targetName + " failed: " + error, why);
			break;
		case IScriptRequestData::kGetPropertyRequest:
		case IScriptRequestData::kPutPropertyRequest:
		{
			std::string property = askedName;
			if (asked != nil && asked->GetScriptID() != returnData.GetRequestID() && target != nil)
			{
				// Several properties in one request (p_Properties): the one refused is the return data's.
				const ScriptInfo::PropertyProviderPacket* const packet = target->FindProperty(returnData.GetRequestID());
				if (packet != nil && packet->Element() != nil)
					property = packet->Element()->GetName().GetUTF8String();
				else
				{
					Utils<IINXInfo> info;
					if (info.Exists())
						property = Utf8(info->GetPropertyName(target->GetScriptID(), returnData.GetRequestID()));
				}
			}
			Add(std::string(request->GetRequestType() == IScriptRequestData::kPutPropertyRequest ? "value not taken: " : "value not read: ")
				+ property + " on " + targetName + " - " + error + note, why);
			break;
		}
		default:
			Add("request on " + targetName + " failed: " + error, why);
			break;
	}
}

namespace
{
IINXErrorHandler* CreateHandler()
{
	return static_cast<IINXErrorHandler*>(::CreateObject(kKESINXErrorHandlerBoss, IID_IINXERRORHANDLER));
}

IINXManager* QueryManager()
{
	ISession* const session = GetExecutionContextSession();
	return session != nil ? session->QueryINXManager() : nil;
}

//========================================================================================
// app.kesCheckFile's reading.
//========================================================================================

/** The check's sessions are its own while it stands. */
class CheckScope
{
public:
	explicit CheckScope(Session& all) : fWas(gCheckSession)
	{
		++gCheckDepth;
		gCheckSession = &all;
	}
	~CheckScope()
	{
		--gCheckDepth;
		gCheckSession = fWas;
	}
private:
	Session* fWas;
};

/** Why a file was not read at all, after "could not read it": InDesign's own words for the error where it has words that
	stand alone (none with a "^1" left to fill), and only when the reader itself said nothing - its own line says more. */
std::string WhyNotRead(ErrorCode code)
{
	std::string words;
	if (code != kSuccess && code != kFailure && (gCheckSession == nil || gCheckSession->fLines.empty()))
	{
		words = OneLine(ErrorUtils::PMGetErrorString(code).GetUTF8String());
		if (words.find('^') != std::string::npos)
			words.clear();
		if (words.empty() && code == kSnippetWrongDocType)
			words = "it is of a type InDesign does not place (the type in its first <?aid ... ?>, or its SnippetType)";
	}
	if (words.empty() && (gCheckSession == nil || gCheckSession->fLines.empty()))
		words = "InDesign gave no reason: it may be no such file at all (an IDML is a zip package, a snippet XML)";
	return (words.empty() ? std::string() : " - " + words) + " (InDesign error " + std::to_string(code) + ")";
}

/** File > Open Recent left as it was: a file the open put on it taken off, and room made first when the list is full - a full
	list drops its oldest without a word. */
class RecentKept
{
public:
	RecentKept()
	{
		if (!fRecent.Exists() || fRecent->SystemPolicyProhibitsList())
			return;
		fMax = fRecent->GetFileMax();
		const int32 n = fRecent->GetFileCount();
		for (int32 i = 0; i < n; ++i)
		{
			const PMString* const path = fRecent->GetNthPathName(i);
			if (path != nil)
				fBefore.push_back(*path);
		}
		if (n >= fMax && fRecent->SetFileMax(fMax + 1) == kSuccess)
			fRaised = true;
		fRead = true;
	}
	~RecentKept()
	{
		if (!fRead)
			return;
		std::vector<IDFile> added;
		const int32 n = fRecent->GetFileCount();
		for (int32 i = 0; i < n; ++i)
		{
			const PMString* const path = fRecent->GetNthPathName(i);
			const IDFile* const file = fRecent->GetNthFile(i);
			if (path != nil && file != nil && std::find(fBefore.begin(), fBefore.end(), *path) == fBefore.end())
				added.push_back(*file);
		}
		for (size_t i = 0; i < added.size(); ++i)
			fRecent->RemoveFile(&added[i]);
		if (fRaised)
			fRecent->SetFileMax(fMax);
		ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	}
private:
	Utils<Facade::IRecentFileListFacade>	fRecent;
	std::vector<PMString>					fBefore;
	int32									fMax = 0;
	bool									fRaised = false;
	bool									fRead = false;
};

void CloseQuietly(UIDRef& doc)
{
	if (doc == UIDRef::gNull)
		return;
	KESDocWatch::Quiet quiet;
	Utils<IDocumentUtils> documentUtils;
	InterfacePtr<IDocFileHandler> handler(documentUtils.Exists() ? documentUtils->QueryDocFileHandler(doc) : nil);
	if (handler != nil && handler->CanClose(doc))
		handler->Close(doc, K2::kSuppressUI, kFalse /*allowCancel*/, IDocFileHandler::kProcess);
	doc = UIDRef::gNull;
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
}

/** An IDML or INX opened without a window and closed unsaved. */
void ReadByOpening(const IDFile& file, std::vector<std::string>& lines)
{
	KESDocWatch::Quiet quiet;
	RecentKept recent;
	Utils<IDocumentCommands> commands;
	if (!commands.Exists())
	{
		lines.push_back("not opened: InDesign's document commands are not reachable");
		return;
	}
	UIDRef doc = UIDRef::gNull;
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	const ErrorCode opened = commands->Open(&doc, file, K2::kSuppressUI, IOpenFileCmdData::kOpenDefault,
											IOpenFileCmdData::kNotUseLockFile, kFalse /*showInWindow*/);
	const ErrorCode global = ErrorUtils::PMGetGlobalErrorCode();
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	if (opened != kSuccess || doc == UIDRef::gNull)
		lines.insert(lines.begin(), "not opened: InDesign could not read it" + WhyNotRead(opened != kSuccess ? opened : global));
	CloseQuietly(doc);
}

/** A document made to read a snippet into: one page, no window. */
UIDRef MakeScratchDocument()
{
	Utils<IDocumentCommands> commands;
	InterfacePtr<ICommand> newDoc(commands.Exists() ? commands->CreateNewCommand(K2::kSuppressUI) : nil);
	InterfacePtr<INewDocCmdData> newDocData(newDoc, UseDefaultIID());
	if (newDocData == nil)
		return UIDRef::gNull;
	newDocData->SetCreateBasicDocument(kFalse);
	newDocData->SetNewDocumentPageSize(PMPageSize(PMReal(612), PMReal(792)));
	newDocData->SetNumPages(1);
	newDocData->SetPagesPerSpread(1);
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	const bool made = CmdUtils::ProcessCommand(newDoc) == kSuccess && newDoc->GetItemListReference().Length() > 0;
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	return made ? newDoc->GetItemListReference().GetRef(0) : UIDRef::gNull;
}

/** What kind of snippet a file says it holds - its <?aid SnippetType="..."?>; "" when it says none, or one InDesign has not. Asked of the file's head as
	InDesign's own InCopy filter asks (source/open/components/incopyimport, InCopyImportProvider::ImportThis). `code`: what
	InDesign said of the head. */
std::string KindOf(const IDFile& file, ErrorCode& code)
{
	code = kFailure;
	InterfacePtr<IINXManager> manager(QueryManager());
	InterfacePtr<IPMStream> stream(StreamUtil::CreateFileStreamRead(file, kOpenIn));
	InterfacePtr<IINXImportValidation> validation(static_cast<IINXImportValidation*>(::CreateObject(kSnippetImportValidationBoss, IID_IINXIMPORTVALIDATION)));
	InterfacePtr<IStringData> kind(validation, IID_ISTRINGDATA);
	if (manager == nil || stream == nil || kind == nil)
		return std::string();
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	code = manager->ValidateINX(stream, validation);
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	stream->Close();
	return kind->GetString().GetUTF8String();
}


/** A story made in the document, in no frame: what InDesign's own InCopy filter reads an InCopy story into. */
UIDRef MakeStory(const UIDRef& doc)
{
	InterfacePtr<ICommand> newStory(CmdUtils::CreateCommand(kNewStoryCmdBoss));
	InterfacePtr<IUIDData> where(newStory, IID_IUIDDATA);
	InterfacePtr<IStoryUserAccess> access(newStory, IID_ISTORYUSERACCESS);
	if (where == nil || access == nil)
		return UIDRef::gNull;
	access->SetStoryAccess(kUserAccessible);
	where->Set(doc.GetDataBase(), doc.GetUID());
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	const bool made = CmdUtils::ProcessCommand(newStory) == kSuccess && newStory->GetItemListReference().Length() > 0;
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	return made ? newStory->GetItemListReference().GetRef(0) : UIDRef::gNull;
}

/** The snippet read into the document's first spread - the SDK's own way to import one (codesnippets
	SnpImportExportSnippet::ImportToElement: ISnippetImport::ImportFromStream, the spread's IDOMElement the parent) - and an InCopy
	story, a snippet too, into a story made for it.
	ITS OWN FUNCTION: nothing of the document may still be held when it closes - an ISpreadList left in scope made InDesign
	shut itself down ("CloseDocCmd - document is still referenced", 2026-12-17).
	NOT kImportAndPlaceCmdBoss: an .idms placed that way into this windowless document crashed InDesign (2026-12-17 - a null
	read in GENERIC PAGE ITEM.RPLN, under OPEN PLACE.RPLN). */
void ImportInto(const UIDRef& doc, const IDFile& file, bool intoStory, std::vector<std::string>& lines)
{
	InterfacePtr<ISpreadList> spreads(doc, UseDefaultIID());
	const UIDRef spreadRef = (spreads != nil && spreads->GetSpreadCount() > 0)
								 ? UIDRef(doc.GetDataBase(), spreads->GetNthSpreadUID(0)) : UIDRef::gNull;
	InterfacePtr<IDOMElement> parent(intoStory ? MakeStory(doc) : spreadRef, UseDefaultIID());
	InterfacePtr<IPMStream> stream(parent != nil ? static_cast<IPMStream*>(StreamUtil::CreateFileStreamRead(file, kOpenIn)) : nil);
	Utils<ISnippetImport> snippets;
	if (parent == nil || stream == nil || !snippets.Exists())
	{
		lines.push_back("not placed: the file could not be made ready to read");
		return;
	}
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	const ErrorCode read = snippets->ImportFromStream(stream, parent, kInvalidClass, K2::kSuppressUI);
	const ErrorCode global = ErrorUtils::PMGetGlobalErrorCode();
	ErrorUtils::PMSetGlobalErrorCode(kSuccess);
	stream->Close();
	if (read != kSuccess)
		lines.insert(lines.begin(), "not placed: InDesign could not read it" + WhyNotRead(global != kSuccess ? global : read));
}

/** A snippet, or an InCopy file, read into a document of its own, made for it and closed unsaved.
	NOT ONE OF NO KIND: ISnippetImport::ImportFromStream, asked to tell the kind itself (kInvalidClass), then reads through nothing
	and InDesign ends (INXCORE.RPLN, measured 2026-12-23 on 21.6.1 - placing such a file by hand or by script does the same). */
void ReadSnippet(const IDFile& file, bool inCopy, std::vector<std::string>& lines)
{
	ErrorCode head = kSuccess;
	const std::string kind = KindOf(file, head);
	if (kind.empty())
	{
		lines.push_back(head != kSuccess ? "not placed: InDesign could not read it" + WhyNotRead(head)
						: std::string("not placed: the file does not say what kind of snippet it is - <?aid SnippetType=\"PageItem\"?>, or "
									  "\"InCopyInterchange\" for a story, must stand on its own after the first <?aid ... ?>. Do not place the "
									  "file: InDesign ends unexpectedly (crashes) reading one without"));
		return;
	}
	KESDocWatch::Quiet quiet;
	UIDRef doc = MakeScratchDocument();
	if (doc == UIDRef::gNull)
	{
		lines.push_back("not placed: no document could be made to place it in");
		return;
	}
	ImportInto(doc, file, inCopy && kind != kPageItemSnippetType, lines);
	CloseQuietly(doc);
}

/** How app.kesCheckFile reads a file, by its extension. */
enum Way
{
	kNoWay = 0,			///< none of InDesign's XML forms
	kByOpening,
	kBySnippet,
	kByInCopy,			///< an InCopy story, or a graphic's page item
	kNotByInDesign		///< one InDesign does not open by itself
};

Way WayOf(const std::string& extension)
{
	static const struct { const char* fExtension; Way fWay; } ways[] =
	{
		{ "idml", kByOpening }, { "inx", kByOpening },
		{ "idms", kBySnippet }, { "inds", kBySnippet },
		{ "icml", kByInCopy }, { "incx", kByInCopy },
		{ "icma", kNotByInDesign }, { "icap", kNotByInDesign }, { "idap", kNotByInDesign }
	};
	for (const auto& one : ways)
		if (extension == one.fExtension)
			return one.fWay;
	return kNoWay;
}
}	// anonymous namespace


void KESImportProblems::Install()
{
	if (gInstalled)
		return;
	InterfacePtr<IINXManager> manager(QueryManager());
	if (manager == nil)
		return;
	IINXManager::CreateINXErrorHandler previous = nil;
	manager->GetINXErrorHandler(&previous);
	gPrevious = (previous == CreateHandler) ? nil : previous;
	manager->SetINXErrorHandler(CreateHandler);
	gInstalled = true;
}

void KESImportProblems::Shutdown()
{
	if (gAlertTimer != nil)
	{
		gAlertTimer->StopTimer();
		gAlertTimer->Release();		// it holds a function of this DLL's
		gAlertTimer = nil;
	}
	gAlertText.clear();
	if (!gInstalled)
		return;
	gInstalled = false;
	InterfacePtr<IINXManager> manager(QueryManager());
	if (manager == nil)
		return;
	IINXManager::CreateINXErrorHandler now = nil;
	manager->GetINXErrorHandler(&now);
	if (now == CreateHandler)
		manager->SetINXErrorHandler(gPrevious);
}

std::string KESImportProblems::TakeNotice()
{
	std::lock_guard<std::mutex> lock(gMutex);
	std::string text;
	int said = 0;
	for (size_t i = 0; i < gSessions.size(); ++i)
	{
		Session& s = gSessions[i];
		if (s.fTold)
			continue;
		s.fTold = true;
		if (++said > 3)
			continue;		// counted below
		const size_t n = Count(s);
		text += std::string(text.empty() ? "" : "\n\n") + "[!] INDESIGN SKIPPED " + std::to_string(n) + (n == 1 ? " THING" : " THINGS")
				+ " READING " + WhatSaid(s) + ":";
		const size_t shown = std::min<size_t>(s.fLines.size(), 6);
		for (size_t j = 0; j < shown; ++j)
			text += (j == 0 ? " " : "; ") + LineSaid(s.fLines[j]);
		if (s.fLines.size() > shown || s.fLeftOut > 0)
			text += "; and " + std::to_string(s.fLines.size() - shown + s.fLeftOut) + " more";
		text += ". What was skipped is not in the document.";
		if (s.fAlerted)
			text += " A warning of it stands for the person once this call ends: list_modal_dialogs reads it, answer_modal_dialog"
					" answers it (a script at userInteractionLevel NEVER_INTERACT raises none).";
		const size_t harmless = CountHarmless(s);
		if (harmless > 0)
			text += " " + std::to_string(harmless) + (harmless == 1 ? " harmless line" : " harmless lines")
					+ " left out (app.kesImportMessages).";
	}
	if (said > 3)
		text += "\n\n[!] AND " + std::to_string(said - 3) + " MORE READINGS THAT SKIPPED THINGS.";
	if (!text.empty())
		text += " (app.kesImportProblems lists the last reading's; app.kesCheckFile(file) reads a file and keeps nothing.)";
	return text;
}

ErrorCode KESImportProblems::Access(ScriptID propID, IScriptRequestData* data, IScript* script, std::string& why)
{
	if (propID.Get() == p_KESImportProblems || propID.Get() == p_KESImportMessages)
	{
		// The problems - and for app.kesImportMessages (2026-12-18) the harmless lines too, marked.
		std::vector<std::string> lines;
		{
			std::lock_guard<std::mutex> lock(gMutex);
			if (gHaveLast)
				Said(gLast, propID.Get() == p_KESImportMessages, lines);
		}
		data->AppendReturnData(script, propID, KESScriptFile::Lines(lines));
		return kSuccess;
	}

	// app.kesImportAlert ("off" kept when false) and app.kesImportAlertHarmless (2026-12-18 - "on" kept when true): the two choices
	//  KMCP > Preferences turns too.
	const bool harmless = (propID.Get() == p_KESImportAlertHarmless);
	const char* const label = harmless ? kAlertHarmlessLabel : kAlertLabel;
	if (data->IsPropertyGet())
	{
		const std::string kept = KESAppLabel::Read(label);
		ScriptData out;
		out.SetBoolean((harmless ? kept == "on" : kept != "off") ? kTrue : kFalse);
		data->AppendReturnData(script, propID, out);
		return kSuccess;
	}
	ScriptData value;
	bool16 on = kTrue;
	if (data->ExtractRequestData(propID, value) != kSuccess || value.GetBoolean(&on) != kSuccess)
	{
		why = harmless
			? "give true to have the person's warning list the harmless lines too, false not to"
			: "give true to have a person warned when an IDML, a snippet or an InCopy story opened or placed had things skipped, false not to";
		return kInvalidParameterError;
	}
	if (!KESAppLabel::Write(label, harmless ? (on ? "on" : "") : (on ? "" : "off")))
	{
		why = std::string("the choice could not be kept in the application label ") + label + ": InDesign did not take the write";
		return kFailure;
	}
	return kSuccess;
}

ErrorCode KESImportProblems::Check(IScriptRequestData* data, IScript* script, std::string& why)
{
	IDFile file;
	if (!KESScriptFile::Given(data, file, why))
		return kInvalidParameterError;
	PMString extension;
	FileUtils::GetExtension(file, extension);
	extension.ToLower();
	const std::string ext = extension.GetUTF8String();
	const Way way = WayOf(ext);
	if (way == kNoWay)
	{
		why = "give an IDML (.idml), an INX document (.inx), a snippet (.idms, .inds) or an InCopy story (.icml, .incx) - \"" + ext
			  + "\" is none of them";
		return kInvalidParameterError;
	}
	if (way == kNotByInDesign)
	{
		why = "InDesign does not open an InCopy assignment or package (." + ext
			  + ") by itself, so it has nothing to say of one - app.kesValidateFile(file) checks it against InDesign's schema";
		return kInvalidParameterError;
	}
	if (!gInstalled)
	{
		why = "InDesign's reader is not listened to: the INX manager was not reachable when InDesign started";
		return kFailure;
	}

	// The second argument (2026-12-18): the harmless lines too, marked.
	bool harmlessToo = false;
	if (!KESScriptFile::HarmlessToo(data, harmlessToo, why))
		return kInvalidParameterError;

	// The reading's sessions gathered into one; "not opened" / "not placed" first, then the problems, then - asked for - the
	// harmless lines.
	std::vector<std::string> lines;
	{
		Session all;
		{
			CheckScope scope(all);
			if (way == kByOpening)
				ReadByOpening(file, lines);
			else
				ReadSnippet(file, way == kByInCopy, lines);
		}
		Said(all, harmlessToo, lines);
	}
	data->AppendReturnData(script, ScriptID(e_KESCheckFile), KESScriptFile::Lines(lines));
	return kSuccess;
}

// End, KESImportProblems.cpp.
