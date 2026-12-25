//========================================================================================
//
//  IKESLogReader.h
//
//  What a log dialog reads the command log through (KESLog.h: what the log is and what it keeps). The dialog is not KES's own: it is
//  Kohaku MCP for Adobe InDesign's (KIDMCPUILogDialog there).
//
//  WHY AN INTERFACE: the log is kept by KES's model half, where the command interceptor and Python write it, and the dialog is in
//  another plug-in's UI half - separate DLLs. This interface is what crosses. The model half adds it to kSessionBoss: one log for
//  the application, found where the dialog finds the session.
//  Only ever ADD a method, at the END: the dialog calls these through the vtable.
//
//========================================================================================
#pragma once
#ifndef __IKESLogReader_h__
#define __IKESLogReader_h__

#include <string>
#include <vector>

#include "IPMUnknown.h"
#include "KESDoorID.h"

/** The command log, read. On kSessionBoss. Main thread (the dialog's). */
class IKESLogReader : public IPMUnknown
{
public:
	enum { kDefaultIID = IID_IKESLOGREADER };

	/** Every line held, oldest first, when anything changed since `generation` - otherwise nothing is copied. Each text is the
		whole line as it is shown, the time first (UTF-8).
		@param generation IN what the last call returned; 0 the first time.
		@param kinds OUT each line's kind (KESLog::Kind): 1 command, 5 output, 2 a call from outside InDesign and 6
			   what it answered (3 and 4 are written by nothing now).
		@param flags OUT a command line's flags (KESLog::Flag): 1 inner, 2 nameless, 4 one this plug-in hides from the main
			   view - the dialog's main view shows a command with none; 0 for the other kinds.
		@param scripts OUT a call's script on one line, empty for the rest - shown after the line's text while the
			   dialog's Scripts box is ticked.
		@param firstSeq OUT the first line's number - lines are numbered one after another, so the dialog can tell how many of
			   the oldest went since it last read, and keep a person's place.
		@return the generation now: `generation` itself when nothing changed. */
	virtual uint64 Lines(uint64 generation, std::vector<std::string>& texts, std::vector<int32>& kinds, std::vector<int32>& flags,
						 std::vector<std::string>& scripts, uint64& firstSeq) = 0;

	/** How many lines are held - at most 2,000 (KESLog::kKeep). */
	virtual int32 Held() = 0;

	/** Forgets every line held (the dialog's Clear). */
	virtual void Clear() = 0;

	/** Whether what each call from outside InDesign answers is kept as lines of its own (kind 6) from now on - the dialog's Answers box
		(KESLog::KeepAnswers). */
	virtual void KeepAnswers(bool16 on) = 0;

	/** Runs one line of Python a person typed into the dialog; the names a line makes are kept for the next. The
		line and what it gave - what it printed, then its last expression's value, or its error - go into the log as output
		lines (kind 5). While a Python script is running the line is not run, and the log says so. */
	virtual void RunLine(const std::string& python) = 0;

	/** Puts text (UTF-8) on the clipboard for the dialog's Copy, through the model half's KESClipboard - the way
		app.kesClipboardText sets it.
		@param why OUT why not, when it answers kFalse - the clipboard is then as it was, or empty when Windows refused. */
	virtual bool16 Copy(const std::string& utf8, std::string& why) = 0;
};

#endif // __IKESLogReader_h__
