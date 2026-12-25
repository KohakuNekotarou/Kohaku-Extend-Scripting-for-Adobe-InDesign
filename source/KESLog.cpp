//========================================================================================
//
//  KESLog.cpp - the command log's memory (KESLog.h: what it is for and what it keeps).
//
//  ONE LOCK. The main thread adds the command lines, and the dialog reads everything from it; a Python script's output may come
//  from any thread, and a call from outside InDesign adds its lines from the MCP side's server threads.
//  Everything held is under gMutex, and nothing done under it calls out of this file. (What tells inner commands apart is the main
//  thread's alone, and not under it.)
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include <windows.h>		// GetLocalTime

#include <algorithm>		// find - kQuietClasses
#include <atomic>
#include <cstdio>
#include <deque>
#include <intrin.h>			// _AddressOfReturnAddress - where on the stack a command arrives (AddCommand)
#include <iterator>
#include <mutex>
#include <utility>			// pair - where a text's lines begin and end (AddLines)

#include "DocFrameworkID.h"			// kFileListGetNthFileCmdBoss - one of kQuietClasses
#include "HyperlinkID.h"			// kMarkXRefsForStoryChangeCmdBoss - one of kQuietClasses
#include "ICommand.h"
#include "LayoutUIID.h"				// kMoveReferencePointCmdBoss - one of kQuietClasses (an id only: nothing of the UI is called)
#include "XPID.h"					// kXPItemXPChangedCmdBoss, kXPItemXPPrePostCmdBoss - two of kQuietClasses
#include "IDThreadingPrimitives.h"	// IsMainThreadDomain - only the main thread's commands are logged
#include "PersistUtils.h"			// GetClass - the command's boss
#include "PMString.h"

#include "KESCmdNames.h"
#include "KESLog.h"

namespace
{
	/** One line, as the dialog shows it. */
	struct Line
	{
		uint64		fSeq;		// consecutive: the deque's front has the smallest, so a line is found by subtraction
		int32		fKind;		// KESLog::Kind
		int32		fFlags;		// KESLog::Flag, a command's
		std::string	fText;		// the whole line, the time first
		std::string	fScript;	// a tools/call's script, on one line - the dialog puts it after fText while Scripts is ticked
	};

	/** The commands hidden from the dialog's main view (All commands shows them) - grown here as they are met. For each: what it is,
		and why it is noise.
		A nameless command is hidden by its Flag already; a class here is one that has a name, or one worth naming anyway.
		ICommand::GetUndoability does not answer this in the list's place: kAutoUndo (undone with another step, never on the undo
		menu) is also what commands a person gives say - Set Active Layer, Set Guide Prefs, the screen mode, Setting Find String.
		(Measured, 943 commands of an editing session: outside another command four classes here came, all kAutoUndo; the pre-
		and post-pass came only inside one, and there said either.) */
	const ClassID kQuietClasses[] =
	{
		// The list of recent files being read, one command a file - whenever InDesign builds its menus or its Home screen again.
		kFileListGetNthFileCmdBoss,
		// InDesign's own bookkeeping after an edit, never anything a person did (a text frame and a table made by one script brought
		// these between the commands that made them, two and three times over):
		// "Mark Cross-References" - a story's cross-references marked for updating after its text changed;
		kMarkXRefsForStoryChangeCmdBoss,
		// "Item XP Changed" - an item's transparency bookkeeping after it changed;
		kXPItemXPChangedCmdBoss,
		// ...and its pre- and post-pass, whose undo name is a placeholder ("Test" - in the Japanese UI, too).
		kXPItemXPPrePostCmdBoss,
		// "Move Reference Point" - the Control and Transform panels' reference point following the selection: one at every
		// change of the text selection - the panels' state, never an edit.
		kMoveReferencePointCmdBoss,
	};

	bool Listed(const ClassID& cls)
	{
		return std::find(std::begin(kQuietClasses), std::end(kQuietClasses), cls) != std::end(kQuietClasses);
	}

	std::mutex			gMutex;				// the lines and their numbers
	std::deque<Line>	gLines;
	uint64				gNextSeq    = 1;
	uint64				gGeneration = 1;	// moves on every change; the dialog asks with the one it last saw
	// Calls begun (CallBegan) and not yet ended: the command lines meanwhile are theirs, and indented under them.
	// (A call that only waits leaves the main thread free: what the person does meanwhile is indented too.)
	std::atomic<int>	gToolsOpen(0);
	std::atomic<bool>	gKeepAnswers(false);

	/** What a line of the kind begins with: the local time, to the millisecond, and the kind as a word - "13:05:41.120 CMD    ". The
		words are padded so what follows them starts in one column (the dialog's font is proportional, so nearly). */
	std::string Head(int32 kind)
	{
		const char* word = "?      ";
		switch (kind)
		{
			case KESLog::kCommand:	word = "CMD    "; break;
			// (A tools/call is "KMCP", not "TOOL": in InDesign a tool is the toolbox's.)
			case KESLog::kTool:		word = "KMCP   "; break;
			case KESLog::kAnswer:	word = "ANS    "; break;
			case KESLog::kOutput:	word = "OUT    "; break;
		}
		SYSTEMTIME t;
		::GetLocalTime(&t);
		char text[32];
		sprintf_s(text, "%02u:%02u:%02u.%03u %s", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, word);
		return text;
	}

	/** Adds one line, and answers it; the oldest goes when there are more than kKeep. The caller holds gMutex. */
	Line& Push(int32 kind, int32 flags, std::string text)
	{
		gLines.push_back(Line{ gNextSeq, kind, flags, std::move(text), std::string() });
		++gNextSeq;
		if (gLines.size() > KESLog::kKeep)
			gLines.pop_front();
		++gGeneration;
		return gLines.back();
	}

	/** A call under way: where on the stack its return address lies, and that address. */
	struct Call
	{
		const uintptr_t*	fAt;
		uintptr_t			fReturns;
	};

	// The last outermost command, for telling the commands inside it apart (InsideAnother says how): where on the stack it arrived (0:
	// none, or its calls could not be read), and the call that processes it with the call around that one. MAIN THREAD ONLY - only the
	// main thread's commands come here - so not under gMutex. Of the command itself nothing is held.
	uintptr_t	gOuterStack = 0;
	Call		gOuterCalls[2];

	/** The call that processes the command arriving now, and the one around it.
		@param stack IN where AddCommand's return address lies: from there up, AddCommand's call and the interceptor's are passed over.
		@return false when they could not be read. */
	bool ReadCalls(uintptr_t stack, Call (&calls)[2])
	{
		const int kPassedOver = 2, kWanted = 2;
		CONTEXT at;
		::RtlCaptureContext(&at);
		for (int met = 0; met < kPassedOver + kWanted;)
		{
			DWORD64 module = 0, frame = 0;
			void* handler = nil;
			PRUNTIME_FUNCTION const function = ::RtlLookupFunctionEntry(at.Rip, &module, nil);
			if (function == nil)
				return false;
			::RtlVirtualUnwind(UNW_FLAG_NHANDLER, module, at.Rip, function, &at, &handler, &frame, nil);
			const uintptr_t* const returned = reinterpret_cast<const uintptr_t*>(at.Rsp) - 1;		// a call returns by taking its address off
			if (reinterpret_cast<uintptr_t>(returned) < stack)
				continue;				// this file's own calls
			if (met >= kPassedOver)
				calls[met - kPassedOver] = Call{ returned, *returned };
			++met;
		}
		return true;
	}

	/** Is the command that arrives now processed INSIDE ANOTHER COMMAND'S WORK? One that is not is the outermost from here on.
		The interceptor is told before a command runs and never after, and the ways to ask the processor (GetCurrentCommand,
		IsProcessorStackEmpty) are marked "for internal use only" in ICommandProcessor.h, so this plug-in does not call them. It looks
		at its own stack: this command is inside when it arrives DEEPER than the last outer one did AND THE TWO CALLS THAT ONE WAS
		PROCESSED BY ARE STILL THERE - their return addresses stand where they stood until they return, and what is called next writes
		over them. They are read only where they lie on the stack this runs on, above here: memory that is there.
		ICommand::IsDone does not answer it: a command that fails is never done, and one whose notification still processes others is
		done already. (Tested on 6,000 commands of an editing session and of twenty things that fail: each told right.)
		@param stack IN where AddCommand's return address lies. */
	bool InsideAnother(uintptr_t stack)
	{
		const void* const stackEnds = reinterpret_cast<const NT_TIB*>(::NtCurrentTeb())->StackBase;
		if (stack < gOuterStack && gOuterCalls[1].fAt < stackEnds
			&& std::all_of(std::begin(gOuterCalls), std::end(gOuterCalls), [](const Call& call) { return *call.fAt == call.fReturns; }))
			return true;
		gOuterStack = ReadCalls(stack, gOuterCalls) ? stack : 0;
		return false;
	}

	/** The command's undo name, translated, as UTF-8 on one line - "Typing", "New Page Item"; empty for a command that has none.
		(ICommand::SetName takes any text, and a line of the log is one line.) */
	std::string NameOf(ICommand* cmd)
	{
		PMString name;
		cmd->GetName(&name);
		if (name.empty())
			return std::string();
		name.Translate();		// the main thread's, as KESCmdWatch's (AddCommand logs no other thread)
		return KESLog::OneLine(name.GetUTF8String(), 300);
	}
}

/* AddCommand
*/
void KESLog::AddCommand(ICommand* cmd)
{
	try
	{
		if (!IDThreading::IsMainThreadDomain())
			return;

		const bool inner = InsideAnother(reinterpret_cast<uintptr_t>(_AddressOfReturnAddress()));
		const std::string name = NameOf(cmd);
		const ClassID cls = ::GetClass(cmd);
		const std::string boss = "(" + KESCmdNames::Word(cls.Get()) + ")";
		const int32 flags = (inner ? kInner : 0) | (name.empty() ? kNameless : 0) | (Listed(cls) ? kListed : 0);

		std::string text = Head(kCommand);
		if (gToolsOpen.load() > 0)
			text += "  ";
		if (inner)
			text += "  ";
		text += name.empty() ? boss : name + "  " + boss;

		std::lock_guard<std::mutex> lock(gMutex);
		Push(kCommand, flags, std::move(text));
	}
	catch (...)
	{
		// Standing inside InDesign's command processing (KESCmdWatch): nothing may leave here. A lost line is the whole cost.
	}
}

/* OneLine
*/
std::string KESLog::OneLine(const std::string& text, size_t limit)
{
	std::string out;
	size_t chars = 0;
	bool ended = false;		// a line has ended since the last character put out: the next line's indent is dropped
	for (size_t i = 0; i < text.size(); ++i)
	{
		const unsigned char c = static_cast<unsigned char>(text[i]);
		if (c == '\r' || c == '\n')
		{
			ended = true;
			continue;
		}
		if (ended)
		{
			if (c == ' ' || c == '\t')
				continue;
			ended = false;
			if (!out.empty())		// said in front of the next line, so line ends at the very end say nothing
			{
				out += " / ";
				chars += 3;
			}
		}
		if ((c & 0xC0) != 0x80)		// not a UTF-8 continuation byte: a character begins here
		{
			if (chars >= limit)
				return out + "...";
			++chars;
		}
		out += (c < 0x20) ? ' ' : static_cast<char>(c);
	}
	return out;
}

namespace
{
	/** A text as lines of one kind, under the head when there is one: of more than `most` lines the first and the last halves
		are kept and how many went between them is said. Never throws. */
	void AddLines(KESLog::Kind kind, const std::string* head, const std::string& text, size_t most)
	{
		try
		{
			// To the end of the last line that holds anything; and where each line lies in the text, not a copy of it - of a long
			// print a few hundred lines are kept. A line ends as OneLine has it, at \r too: InDesign's own text ends its paragraphs so.
			const size_t last = text.find_last_not_of(" \t\r\n");
			const size_t end = (last == std::string::npos) ? 0 : (std::min)(text.find_first_of("\r\n", last), text.size());
			std::vector<std::pair<size_t, size_t>> lines;		// from, length
			for (size_t from = 0; from < end;)
			{
				const size_t to = (std::min)(text.find_first_of("\r\n", from), end);
				lines.push_back(std::make_pair(from, to - from));
				from = to + ((text.compare(to, 2, "\r\n") == 0) ? 2 : 1);
			}
			const std::string stamp = Head(kind);
			const size_t left = (lines.size() > most) ? lines.size() - most : 0;		// ...out, after the first half
			std::lock_guard<std::mutex> lock(gMutex);
			if (head != nullptr)
				Push(kind, 0, stamp + KESLog::OneLine(*head, 300));
			for (size_t i = 0; i < lines.size(); ++i)
			{
				if (left > 0 && i == most / 2)
				{
					Push(kind, 0, stamp + "  ... " + std::to_string(left) + " lines left out here ...");
					i += left;
				}
				Push(kind, 0, stamp + "  " + KESLog::OneLine(text.substr(lines[i].first, lines[i].second), 500));
			}
		}
		catch (...)
		{
			// (A lost line is the whole cost.)
		}
	}
}

/* AddOutput
*/
void KESLog::AddOutput(const std::string& head, const std::string& text)
{
	AddLines(kOutput, &head, text, kOutputLines);
}

/* KeepAnswers
*/
void KESLog::KeepAnswers(bool on)
{
	gKeepAnswers.store(on);
}

/* KeepsAnswers
*/
bool KESLog::KeepsAnswers()
{
	return gKeepAnswers.load();
}

/* CallBegan
*/
uint64 KESLog::CallBegan(const std::string& text, const std::string& script)
{
	try
	{
		std::string shown = Head(kTool) + text;
		std::lock_guard<std::mutex> lock(gMutex);
		Line& line = Push(kTool, 0, std::move(shown));
		line.fScript = script;
		++gToolsOpen;
		return line.fSeq;
	}
	catch (...)
	{
		return 0;		// (out of memory: no line, and nothing indented)
	}
}

/* CallEnded
*/
void KESLog::CallEnded(uint64 line, const std::string& tail)
{
	if (line == 0)
		return;
	try
	{
		std::lock_guard<std::mutex> lock(gMutex);
		--gToolsOpen;
		if (!gLines.empty() && line >= gLines.front().fSeq)		// (gone otherwise: 2,000 later lines, or Clear)
		{
			gLines[static_cast<size_t>(line - gLines.front().fSeq)].fText += tail;
			++gGeneration;
		}
	}
	catch (...)
	{
	}
}

/* AddAnswer
*/
void KESLog::AddAnswer(const std::string& text)
{
	if (!text.empty())
		AddLines(kAnswer, nullptr, text, kAnswerLines);
}

/* Lines
*/
uint64 KESLog::Lines(uint64 generation, std::vector<std::string>& texts, std::vector<int32>& kinds, std::vector<int32>& flags,
						 std::vector<std::string>& scripts, uint64& firstSeq)
{
	std::lock_guard<std::mutex> lock(gMutex);
	firstSeq = gLines.empty() ? gNextSeq : gLines.front().fSeq;
	if (generation == gGeneration)
		return generation;
	texts.reserve(gLines.size());
	kinds.reserve(gLines.size());
	flags.reserve(gLines.size());
	scripts.reserve(gLines.size());
	for (const Line& line : gLines)
	{
		texts.push_back(line.fText);
		kinds.push_back(line.fKind);
		flags.push_back(line.fFlags);
		scripts.push_back(line.fScript);
	}
	return gGeneration;
}

/* Held
*/
int32 KESLog::Held()
{
	std::lock_guard<std::mutex> lock(gMutex);
	return static_cast<int32>(gLines.size());
}

/* Clear
*/
void KESLog::Clear()
{
	std::lock_guard<std::mutex> lock(gMutex);
	gLines.clear();
	++gGeneration;
}

/* Shutdown
*/
void KESLog::Shutdown()
{
	// (Nothing is held any more; the function stays until KESLog.h, which the MCP side includes, changes for another reason.)
}

// End, KESLog.cpp.
