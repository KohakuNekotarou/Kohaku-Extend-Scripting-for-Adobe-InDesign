//========================================================================================
//
//  KESLog.h - the command log's memory.
//
//  WHAT IT IS FOR: a log as a dialog - the commands the command interceptor sees, flowing past, and what a Python script
//  printed where nobody was reading, each kind shown or hidden, and a save. What happened, line by line: the commands InDesign
//  processed (KESCmdWatch's interceptor), the output of Python scripts (KESPythonLang), and the calls that reached
//  InDesign from outside it, the scripts they carried and what they answered - added by the MCP side (KIDMCPMcpLog reads them
//  off the door's JSON-RPC).
//
//  HELD WHETHER OR NOT THE DIALOG IS OPEN (2026-11-08): the last 2,000 lines, so what ran before it was opened
//  is in it when it opens. IN MEMORY ONLY: nothing here is written to the PC (the dialog's Save... writes where the person chooses).
//  The dialog (KIDMCPUI's KIDMCPUILogDialog) reads it through IKESLogReader.
//
//========================================================================================

#pragma once
#ifndef __KESLog_h__
#define __KESLog_h__

#include <string>
#include <vector>

#include "KESDoor.h"			// KES_API

class ICommand;

namespace KESLog
{
	/** What a line is about. These numbers cross to the UI half (IKESLogReader): add new ones, never renumber.
		kScript and kPerson are written by nothing now - a call's script is on its kTool line (Lines' scripts), and the
		person's own menus, keys and clicks have no lines (the dialog's Person box stands disabled). */
	enum Kind { kCommand = 1, kTool = 2, kScript = 3, kPerson = 4, kOutput = 5, kAnswer = 6 };

	/** A command line's flags (Lines' `flags`). The dialog's main view shows a command with none of them; its All commands box
		shows every one. These numbers cross to the UI half: add new ones, never renumber. */
	enum Flag
	{
		kInner    = 1,	// processed inside another command's work (AddCommand says how that is told)
		kNameless = 2,	// it has no name of its own - nothing the Undo menu could call a step
		kListed   = 4	// one this plug-in hides from the main view (KESLog.cpp's kQuietClasses - grown as they are met)
	};

	/** Lines held: the oldest goes when one more comes. */
	const size_t kKeep = 2000;

	/** A command InDesign is about to process - from KESCmdWatch's interceptor, for every command that is not KIDMCP's own
		housekeeping. Its line: its undo name (translated) and its boss's name (KESCmdNames) - indented under a call still
		running (CallBegan) - and its Flags - inner when it runs inside another command's work (the .cpp says how that is
		told - with public calls only), nameless, listed. Reads the command and nothing else, never the document;
		a command arriving on any thread but the main one is not logged (that is a
		background export's copy of a document). Never throws. */
	void AddCommand(ICommand* cmd);

	/** A call from outside InDesign has begun (the MCP side's KIDMCPMcpLog::ToolBegan, on the door's listening thread or its
		worker): its line of the kind kTool - the time, "KMCP", `text` - with `script` on that line (Lines' scripts). The
		commands from here until CallEnded are indented under it.
		@return the line's number for CallEnded; 0 when no line could be added. Never throws. */
	KES_API uint64 CallBegan(const std::string& text, const std::string& script);

	/** The call has been answered: `tail` goes on the end of its line. Ends the indenting CallBegan began, even when the line
		itself is gone (2,000 later lines, or Clear). Never throws.
		@param line IN what CallBegan returned (0: nothing to do). */
	KES_API void CallEnded(uint64 line, const std::string& tail);

	/** Text on one line, as a line of the log shows it: its line ends said as " / " (a run of them as one, and the blanks
		that indent the next line dropped), any control character as a blank - cut after `limit` characters (UTF-8
		characters, never in half) with "..." after it. Never throws but for memory. */
	KES_API std::string OneLine(const std::string& text, size_t limit);

	/** What a script wrote where nobody was reading (2026-11-15): a Python script's print - a .py of the Scripts panel or of a
		menu, a script another language ran, a function InDesign called back - and, when it failed, its traceback. One line for the run (`head`: the language,
		the script, how it ended) and one for each line of `text`, all of the kind kOutput; of more than kOutputLines lines the
		first and the last halves are kept and how many went between them is said. Any thread. Never throws. */
	const size_t kOutputLines = 400;
	void AddOutput(const std::string& head, const std::string& text);

	/** What a call answered, as lines (2026-11-15): the texts of the answer's blocks - a picture is one line that says so - or
		a refusal's message (the MCP side reads them off the reply - KIDMCPMcpLog::AnswerOf). Lines of the kind kAnswer, after
		the call's commands; of more than kAnswerLines the first and the last halves are kept. ONLY WHILE KeepAnswers(true) - the
		dialog's Answers box: an answer is some forty lines, and kKeep lines are held in all. Any thread. Never throw. */
	const size_t kAnswerLines = 60;
	void KeepAnswers(bool on);
	KES_API bool KeepsAnswers();
	KES_API void AddAnswer(const std::string& text);

	/** Every line held, oldest first - when anything changed since `generation` (a line added, a call ended, a Clear); otherwise
		nothing is copied. Each line is the whole of it as the dialog shows it, the time first.
		@param kinds OUT the Kind of each line. @param flags OUT a command line's Flags (0 for the other kinds).
		@param scripts OUT a call's script on one line (empty for the rest) - shown after its text while the dialog's Scripts box
			   is ticked.
		@param firstSeq OUT the first line's number (lines are numbered one after another from the start; the next line's
			   number when none is held) - how the dialog keeps a person's place while the oldest lines go.
		@return the generation now - `generation` itself when nothing changed. */
	uint64 Lines(uint64 generation, std::vector<std::string>& texts, std::vector<int32>& kinds, std::vector<int32>& flags,
				 std::vector<std::string>& scripts, uint64& firstSeq);

	/** How many lines are held (at most kKeep). */
	int32 Held();

	/** Forgets every line held (the dialog's Clear). Lines already on their way keep coming. */
	void Clear();

	/** Lets go of the command AddCommand holds to tell inner commands apart. Main thread, at the plug-in's shutdown. */
	void Shutdown();
}

#endif // __KESLog_h__
