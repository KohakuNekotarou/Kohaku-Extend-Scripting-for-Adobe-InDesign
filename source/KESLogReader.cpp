//========================================================================================
//
//  KESLogReader.cpp - IKESLogReader on kSessionBoss: how the log dialog reads the command log (KESLog.h).
//
//========================================================================================

#include "VCPlugInHeaders.h"

#include "IKESLogReader.h"

#include "CPMUnknown.h"

#include "KESID.h"
#include "KESClipboard.h"		// ScriptSetText - the dialog's Copy
#include "KESLog.h"
#include "KESPython.h"			// Running - one script at a time
#include "KESPythonLang.h"		// RunText - a line typed into the dialog

/** Hands the dialog the log's lines; holds nothing of its own. */
class KESLogReader : public CPMUnknown<IKESLogReader>
{
public:
	KESLogReader(IPMUnknown* boss) : CPMUnknown<IKESLogReader>(boss) {}

	virtual uint64 Lines(uint64 generation, std::vector<std::string>& texts, std::vector<int32>& kinds, std::vector<int32>& flags,
						 std::vector<std::string>& scripts, uint64& firstSeq) override
	{
		try
		{
			return KESLog::Lines(generation, texts, kinds, flags, scripts, firstSeq);
		}
		catch (...)
		{
			// Out of memory copying 2,000 lines: the dialog keeps what it shows, and asks again on its next tick.
			texts.clear();
			kinds.clear();
			flags.clear();
			scripts.clear();
			return generation;
		}
	}

	virtual int32 Held() override
	{
		return KESLog::Held();
	}

	virtual void Clear() override
	{
		KESLog::Clear();
	}

	virtual void KeepAnswers(bool16 on) override
	{
		KESLog::KeepAnswers(on == kTrue);
	}

	virtual void RunLine(const std::string& python) override
	{
		try
		{
			const std::string head = ">>> " + python;
			if (KESPython::Running())
			{
				KESLog::AddOutput(head, "not run: a Python script is running already - Python here runs one script at a time");
				return;
			}
			// Through the language's runner: InDesign sees a script running, and the names a line makes are kept for the next
			// (beside Kohaku MCP for Adobe InDesign they are the ones its run_python scripts keep, and its Stop window stands over a
			// long line).
			const KESPythonLang::Ran ran = KESPythonLang::RunText(python, nullptr, std::string(), false, false, "input");
			std::string text = ran.out.note + ran.out.printed;		// (the runner's own words - modules read again - lead)
			if (!text.empty() && text.back() != '\n')
				text += "\n";
			if (!ran.ran)
				text += "not run: " + ran.why;
			else if (!ran.out.error.empty())
				text += ran.out.error;
			else if (ran.out.hasValue)
				text += ran.out.value;
			KESLog::AddOutput(head, text);
		}
		catch (...)
		{
			// (Out of memory putting the answer together: the line ran, and its lines are lost.)
		}
	}

	virtual bool16 Copy(const std::string& utf8, std::string& why) override
	{
		return KESClipboard::ScriptSetText(utf8, why) ? kTrue : kFalse;
	}
};

CREATE_PMINTERFACE(KESLogReader, kKESLogReaderImpl)

// End, KESLogReader.cpp.
