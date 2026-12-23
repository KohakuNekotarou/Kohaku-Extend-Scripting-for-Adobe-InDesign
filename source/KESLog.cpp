//========================================================================================
//
//  KESLog.cpp - the command log's memory (KESLog.h: what it is for and what it keeps).
//
//  ONE LOCK. The main thread adds the command lines and the dialog reads everything from it; a Python script's output may
//  come from any thread.
//  A call from outside InDesign adds its line, ends it and adds its answer's lines from the thread it runs on (the MCP side's
//  KIDMCPMcpLog - the door's listening thread and its worker - reads them off the JSON-RPC message and reply).
//  Everything held is under gMutex, and nothing done under it calls out of this file.
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include <windows.h>		// GetLocalTime, GetTickCount64

#include <atomic>
#include <cstdio>
#include <deque>
#include <intrin.h>			// _AddressOfReturnAddress - how deep on the stack a command arrives (AddCommand)
#include <mutex>
#include <sstream>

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

	/** THE COMMANDS THIS PLUG-IN HIDES FROM THE MAIN VIEW (2026-11-08 - grown here as they are met; All commands shows
		them). One line each: what it is, and why it is noise.
		A nameless command is hidden by its Flag already; a class here is one that has a name, or one worth naming anyway. */
	const ClassID kQuietClasses[] =
	{
		// File > Open Recent reading its list - 17 at a time whenever InDesign builds its menus again (measured 2026-11-08).
		kFileListGetNthFileCmdBoss,
		// InDesign's own bookkeeping after an edit, never anything a person did (measured 2026-11-08, using the log: a text frame
		// and a table made by one script brought these between the commands that made them, two and three times over):
		// "Mark Cross-References" - a story's cross-references marked for updating after its text changed;
		kMarkXRefsForStoryChangeCmdBoss,
		// "Item XP Changed" - an item's transparency bookkeeping after it changed;
		kXPItemXPChangedCmdBoss,
		// ...and its pre- and post-pass, whose undo name is a placeholder ("Test" - in the Japanese UI, too).
		kXPItemXPPrePostCmdBoss,
		// "Move Reference Point" - the Control and Transform panels' reference point following the selection: one at every
		// change of the text selection (2026-11-17), the panels' state, never an edit.
		kMoveReferencePointCmdBoss,
	};

	bool Listed(const ClassID& cls)
	{
		for (size_t i = 0; i < sizeof(kQuietClasses) / sizeof(kQuietClasses[0]); ++i)
		{
			if (kQuietClasses[i] == cls)
				return true;
		}
		return false;
	}

	std::mutex			gMutex;				// the lines and their numbers
	std::deque<Line>	gLines;
	uint64				gNextSeq    = 1;
	uint64				gGeneration = 1;	// moves on every change; the dialog asks with the one it last saw
	// Calls begun (CallBegan) and not yet ended: the command lines meanwhile are theirs, and indented under them.
	// A call that waits (wait_for) leaves the main thread free, so the person's commands then are indented too - rare, and said here.
	std::atomic<int>	gToolsOpen(0);

	// THE OUTERMOST COMMAND STILL AT WORK, for telling the commands inside it apart (AddCommand says how). MAIN THREAD ONLY - only
	//  the main thread's commands come here - so it is not under gMutex. An owned reference, let go of when the next outer command
	//  arrives (that is before the next command runs, so before a document a held command named can be closed by one) and at Shutdown.
	ICommand*			gOuter      = nil;
	uintptr_t			gOuterStack = 0;

	/** "13:05:41.120" - the local time, to the millisecond. */
	std::string Now()
	{
		SYSTEMTIME t;
		::GetLocalTime(&t);
		char text[16];
		sprintf_s(text, "%02u:%02u:%02u.%03u", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
		return text;
	}

	/** The kind as a word, padded so what follows it starts in one column (the dialog's font is proportional, so nearly). */
	const char* Word(int32 kind)
	{
		switch (kind)
		{
			case KESLog::kCommand:	return "CMD    ";
			// (A tools/call is "KMCP", not "TOOL": in InDesign a tool is the toolbox's.)
			case KESLog::kTool:		return "KMCP   ";
			case KESLog::kScript:	return "SCRIPT ";
			case KESLog::kPerson:	return "PERSON ";
			case KESLog::kAnswer:	return "ANS    ";
			case KESLog::kOutput:	return "OUT    ";
			default:					return "?      ";
		}
	}

	/** Text on one line: its line ends said as " / " (a run of them as one, and the blanks that indent the next line dropped), a tab
		as a blank, any other control character as a blank - cut after `limit` characters (UTF-8 characters, not bytes, so a
		Japanese one is never cut in half) with "..." after it. */
	std::string OnOneLine(const std::string& text, size_t limit)
	{
		std::string out;
		size_t chars = 0;
		bool broke = false;		// just after a line end: the next line's indent is dropped
		for (size_t i = 0; i < text.size(); ++i)
		{
			const unsigned char c = static_cast<unsigned char>(text[i]);
			if (c == '\r' || c == '\n')
			{
				if (!out.empty() && !broke)
				{
					out += " / ";
					chars += 3;
				}
				broke = true;
				continue;
			}
			if (broke && (c == ' ' || c == '\t'))
				continue;
			broke = false;
			const bool begins = (c & 0xC0) != 0x80;		// not a UTF-8 continuation byte: a character begins here
			if (begins)
			{
				if (chars >= limit)
				{
					out += "...";
					return out;
				}
				++chars;
			}
			out += (c < 0x20) ? ' ' : static_cast<char>(c);
		}
		// A line end at the very end left " / " with nothing after it.
		if (out.size() >= 3 && out.compare(out.size() - 3, 3, " / ") == 0)
			out.erase(out.size() - 3);
		return out;
	}

	/** Adds one line; the oldest goes when there are more than kKeep. The caller holds gMutex. */
	void Push(int32 kind, int32 flags, const std::string& text)
	{
		Line line;
		line.fSeq   = gNextSeq++;
		line.fKind  = kind;
		line.fFlags = flags;
		line.fText  = text;
		gLines.push_back(std::move(line));
		while (gLines.size() > KESLog::kKeep)
			gLines.pop_front();
		++gGeneration;
	}

	/** The command's undo name, translated, as UTF-8 - "Typing", "New Page Item"; empty for a command that has none. */
	std::string NameOf(ICommand* cmd)
	{
		PMString name;
		cmd->GetName(&name);
		if (name.IsEmpty())
			return std::string();
		name.Translate();		// the main thread's, as KESCmdWatch's (AddCommand logs no other thread)
		return name.GetUTF8String();
	}
}

/* AddCommand
*/
void KESLog::AddCommand(ICommand* cmd)
{
	try
	{
		if (cmd == nil || !IDThreading::IsMainThreadDomain())
			return;

		// INSIDE ANOTHER COMMAND'S WORK? The interceptor is told before a command runs and never after, and the two public-
		//  looking ways to ask the processor (GetCurrentCommand, IsProcessorStackEmpty) are filed under "for internal use only"
		//  in ICommandProcessor.h - KES is bound for the Exchange (the same reason KESCmdWatch dropped
		//  GetCurrentCommandSequence, 2026-10-12). So it is told from two public facts: the last outer command has not finished
		//  (ICommand::IsDone), and this one arrives DEEPER ON THE STACK than that one did - a command processed from inside
		//  another's Do is called from inside it. The second fact is what keeps a failed command (never done) from swallowing
		//  every command after it: those arrive from where it did, or from shallower.
		//  A command processed in an outer one's notification, after the outer one is done, reads as outer.
		const uintptr_t stack = reinterpret_cast<uintptr_t>(_AddressOfReturnAddress());
		int32 inner = 0;
		if (gOuter != nil && gOuter->IsDone() == kFalse && stack < gOuterStack)
			inner = 1;
		else
		{
			cmd->AddRef();			// before the Release: the same command can arrive twice
			if (gOuter != nil)
				gOuter->Release();
			gOuter      = cmd;
			gOuterStack = stack;
		}

		const std::string name = NameOf(cmd);
		const ClassID cls = ::GetClass(cmd);
		const char* const boss = KESCmdNames::Find(cls.Get());
		std::string bossText;
		if (boss != nil)
			bossText = boss;
		else
		{
			char number[16];
			sprintf_s(number, "0x%x", static_cast<unsigned int>(cls.Get()));
			bossText = number;
		}
		const int32 flags = (inner != 0 ? kInner : 0) | (name.empty() ? kNameless : 0) | (Listed(cls) ? kListed : 0);

		std::string text = Now() + " " + Word(kCommand);
		if (gToolsOpen.load() > 0)
			text += "  ";
		if (inner != 0)
			text += "  ";
		text += name.empty() ? "(" + bossText + ")" : name + "  (" + bossText + ")";

		std::lock_guard<std::mutex> lock(gMutex);
		Push(kCommand, flags, text);
	}
	catch (...)
	{
		// Standing inside InDesign's command processing (KESCmdWatch): nothing may leave here. A lost line is the whole cost.
	}
}

namespace
{
	/** A text as lines of one kind, under the head when there is one: of more than `most` lines the first and the last halves
		are kept and how many went between them is said. Never throws. */
	void AddLines(KESLog::Kind kind, const std::string* head, const std::string& text, size_t most)
	{
		try
		{
			std::vector<std::string> lines;
			for (size_t from = 0; from < text.size();)
			{
				size_t to = text.find('\n', from);
				if (to == std::string::npos)
					to = text.size();
				lines.push_back(text.substr(from, to - from));
				from = to + 1;
			}
			while (!lines.empty() && lines.back().find_first_not_of(" \t\r") == std::string::npos)
				lines.pop_back();
			const std::string stamp = Now() + " " + Word(kind);
			const size_t count = lines.size(), half = most / 2;
			std::lock_guard<std::mutex> lock(gMutex);
			if (head != nullptr)
				Push(kind, 0, stamp + OnOneLine(*head, 300));
			for (size_t i = 0; i < count; ++i)
			{
				if (count > most && i == half)
				{
					Push(kind, 0, stamp + "  ... " + std::to_string(count - most) + " lines left out here ...");
					i = count - half;
				}
				Push(kind, 0, stamp + "  " + OnOneLine(lines[i], 500));
			}
		}
		catch (...)
		{
			// (A lost line is the whole cost.)
		}
	}

	std::atomic<bool>	gKeepAnswers(false);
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

/* OneLine
*/
std::string KESLog::OneLine(const std::string& text, size_t limit)
{
	return OnOneLine(text, limit);
}

/* CallBegan
*/
uint64 KESLog::CallBegan(const std::string& text, const std::string& script)
{
	try
	{
		const std::string time = Now();
		std::lock_guard<std::mutex> lock(gMutex);
		Push(kTool, 0, time + " " + Word(kTool) + text);
		const uint64 line = gNextSeq - 1;
		gLines.back().fScript = script;
		++gToolsOpen;
		return line;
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
		if (gToolsOpen.load() > 0)
			--gToolsOpen;
		if (!gLines.empty() && line >= gLines.front().fSeq && line - gLines.front().fSeq < gLines.size())
		{
			Line& call = gLines[static_cast<size_t>(line - gLines.front().fSeq)];
			if (call.fSeq == line)
			{
				call.fText += tail;
				++gGeneration;
			}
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
	for (std::deque<Line>::const_iterator it = gLines.begin(); it != gLines.end(); ++it)
	{
		texts.push_back(it->fText);
		kinds.push_back(it->fKind);
		flags.push_back(it->fFlags);
		scripts.push_back(it->fScript);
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
	if (gOuter != nil)
	{
		gOuter->Release();
		gOuter = nil;
	}
	gOuterStack = 0;
}

// End, KESLog.cpp.
