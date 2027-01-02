//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESRubyMarks.cpp - see the header
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IAttrReport.h"
#include "IClassIDData.h"			// which strand kPrivateCreateStrandCmdBoss makes
#include "ICommand.h"
#include "ICommandSequence.h"		// IAbortableCmdSeq
#include "IDocument.h"
#include "IRubyStrand.h"			// IRubyAttrStrand
#include "IScript.h"
#include "IScriptRequestData.h"
#include "IStoryList.h"
#include "ITextAttrBoolean.h"		// kTARubyAttrBoss, kTAMojiRubyBoss
#include "ITextAttrWideString.h"	// kTARubyStringBoss
#include "ITextModel.h"
#include "ITextModelCmds.h"
#include "ITextScriptUtils.h"
#include "ITextStoryThread.h"
#include "IUIDData.h"

// General includes:
#include "AttributeBossList.h"
#include "CJKID.h"					// kRubyAttrStrandBoss and the ruby attributes
#include "CmdUtils.h"
#include "ConditionalTextID.h"		// kHiddenTextBoss
#include "CreateObject.h"
#include "ErrorUtils.h"
#include "InCopySharedID.h"			// kDeletedTextBoss, kNoteDataBoss
#include "RangeData.h"
#include "ScriptData.h"
#include "TextID.h"					// kCharAttrStrandBoss, kPrivateCreateStrandCmdBoss
#include "TextIterator.h"
#include "Utils.h"
#include "WideString.h"

// Project includes:
#include "KESRubyMarks.h"
#include "KESRubyMarkText.h"
#include "KESRubyText.h"			// Drawn - whether a paragraph's composer draws ruby
#include "KESScriptingDefs.h"
#include "KESUtf8.h"

#include <algorithm>
#include <vector>

namespace
{
/* One mark of a text, read or not. */
struct Found
{
	TextIndex						fAt;		// the whole mark, [fAt, fEnd)
	TextIndex						fEnd;
	KESRubyMarkText::MarkPlace		fPlace;
	std::vector<KESRubyMarkText::Run> fRuns;	// none: it is left as it is
	std::u32string					fBase;
	std::u32string					fReading;
	std::string						fWhy;		// why it is left; "" when it is not
};

/* A stretch of a story asked for. */
struct Asked
{
	InterfacePtr<ITextModel>	fModel;
	TextIndex					fFrom;
	TextIndex					fTo;
	bool						fWhole;		// a story's or a document's
};

std::string Utf8(const std::u32string& words)
{
	std::string out;
	for (size_t k = 0; k < words.size(); ++k)
		KESUtf8::Append(out, static_cast<unsigned long>(words[k]));
	return out;
}

ScriptData Words(const std::string& utf8)
{
	PMString words;
	words.SetTranslatable(kFalse);
	words.SetUTF8String(utf8);
	return ScriptData(words);
}

/* The text a script asked about: a document's stories, a story, or a text's own range. */
bool AskedOf(IScript* script, std::vector<Asked>& out, std::string& why)
{
	InterfacePtr<IDocument> doc(script, UseDefaultIID());
	if (doc != nil)
	{
		InterfacePtr<IStoryList> stories(doc, UseDefaultIID());
		for (int32 i = 0; stories != nil && i < stories->GetUserAccessibleStoryCount(); ++i)
		{
			InterfacePtr<ITextModel> model(stories->GetNthUserAccessibleStoryUID(i), UseDefaultIID());
			if (model != nil)
				out.push_back(Asked{ model, 0, model->TotalLength(), true });
		}
		return true;
	}
	InterfacePtr<ITextModel> story(static_cast<ITextModel*>(script->QueryInterface(IID_ITEXTMODEL)));
	if (story != nil)
	{
		out.push_back(Asked{ story, 0, story->TotalLength(), true });
		return true;
	}
	Utils<ITextScriptUtils> textScripts;
	InterfacePtr<ITextModel> model(textScripts.Exists() ? textScripts->QueryTextModel(script) : nil);
	if (model == nil)
	{
		why = "this is asked of a story, a document or a text (a paragraph, a run of characters, app.selection[0])";
		return false;
	}
	const RangeData range = textScripts->GetScriptTextRange(script);
	out.push_back(Asked{ model, range.Start(nil), range.End(), false });
	return true;
}

/* A place the page does not set: hidden by a condition, deleted with Track Changes on, a note. */
bool IsSetAside(ITextModel* model, TextIndex at)
{
	InterfacePtr<ITextStoryThread> thread(model->QueryStoryThread(at, nil, nil));
	const ClassID kind = (thread != nil) ? ::GetClass(thread) : kInvalidClass;
	return kind == kHiddenTextBoss || kind == kDeletedTextBoss || kind == kNoteDataBoss;
}

const char* FaultWords(KESRubyMarkText::MarkFault fault)
{
	switch (fault)
	{
		case KESRubyMarkText::kMarkNotClosed:		return "not closed before the line ends or another one opens";
		case KESRubyMarkText::kMarkEmpty:			return "nothing is in it";
		case KESRubyMarkText::kMarkBarWithoutBase:	return "nothing stands between the bar and it";
		default:									return "no character before it that a reading goes over - a title, or a base that needs a bar at its start";
	}
}

/* Every mark that lies whole inside what was asked, in text order, each with its rubies or the reason it is left. */
void FindMarks(const Asked& asked, const std::vector<std::u32string>& leave, bool titlesToo, std::vector<Found>& out)
{
	const TextIndex total = asked.fModel->TotalLength();
	std::u32string text;
	text.reserve(static_cast<size_t>(total));
	TextIterator it(asked.fModel, 0);
	for (TextIndex k = 0; k < total; ++k, ++it)
		text.push_back(static_cast<char32_t>((*it).GetValue()));

	for (size_t open = text.find(KESRubyMarkText::kMarkOpen, static_cast<size_t>(asked.fFrom));
		 open != std::u32string::npos && static_cast<TextIndex>(open) < asked.fTo;
		 open = text.find(KESRubyMarkText::kMarkOpen, open + 1))
	{
		if (IsSetAside(asked.fModel, static_cast<TextIndex>(open)))
			continue;
		Found one;
		KESRubyMarkText::MarkFault fault = KESRubyMarkText::kMarkRead;
		if (KESRubyMarkText::MarkAtOpen(text, open, one.fPlace, &fault))
		{
			const KESRubyMarkText::MarkPlace& place = one.fPlace;
			one.fAt = static_cast<TextIndex>(place.first);
			one.fEnd = static_cast<TextIndex>(place.close + 1);
			one.fBase.assign(text, place.baseStart, place.open - place.baseStart);
			one.fReading.assign(text, place.open + 1, place.close - place.open - 1);
			// (U+FFFC an anchored object, U+FFFD a glyph with no character of its own: a ruby cannot hold one, and it would go
			//  with the text taken out.)
			if (one.fReading.find_first_of(std::u32string{ 0xFFFC, 0xFFFD }) != std::u32string::npos)
				one.fWhy = "an object or a special glyph stands in the reading";
			else if (std::find(leave.begin(), leave.end(), one.fReading) != leave.end())
				one.fWhy = "left as asked";
			else if (!titlesToo && KESRubyMarkText::MayBeTitle(text, place))
				one.fWhy = "may be a title: hiragana right before it and no bar";
			else
				KESRubyMarkText::RunsOf(text, place, one.fRuns);
		}
		else
		{
			const size_t close = (fault == KESRubyMarkText::kMarkNotClosed) ? open : text.find(KESRubyMarkText::kMarkClose, open);
			one.fAt = static_cast<TextIndex>(open);
			one.fEnd = static_cast<TextIndex>(close + 1);
			one.fPlace = KESRubyMarkText::MarkPlace{ open, open, open, close };
			if (close > open)
				one.fReading.assign(text, open + 1, close - open - 1);
			one.fWhy = FaultWords(fault);
		}
		if (one.fAt >= asked.fFrom && one.fEnd <= asked.fTo)
			out.push_back(one);
	}
}

/* [text, base, reading, why] of each. */
void AppendRows(IScriptRequestData* data, ITextModel* model, const std::vector<Found>& found, ScriptListData& list)
{
	Utils<ITextScriptUtils> textScripts;
	for (size_t k = 0; textScripts.Exists() && k < found.size(); ++k)
	{
		InterfacePtr<IScript> text(textScripts->QueryTextObject(data->GetRequestContext(), model,
			RangeData(found[k].fAt, found[k].fEnd, RangeData::kLeanForward), kInvalidScriptID));
		if (text == nil)
			continue;
		ScriptListData row;
		row.push_back(ScriptData(text));
		row.push_back(Words(Utf8(found[k].fBase)));
		row.push_back(Words(Utf8(found[k].fReading)));
		row.push_back(Words(found[k].fWhy));
		list.push_back(ScriptData(row));
	}
}

/* A story's ruby strand, made when it has none (SnpPerformTextAttrRuby: without it "Resulting ruby composition will be
   unstable!"). */
ErrorCode NeedStrand(ITextModel* model)
{
	InterfacePtr<IRubyAttrStrand> there(static_cast<IRubyAttrStrand*>(model->QueryStrand(kRubyAttrStrandBoss, IRubyAttrStrand::kDefaultIID)));
	if (there != nil)
		return kSuccess;
	InterfacePtr<ICommand> make(CmdUtils::CreateCommand(kPrivateCreateStrandCmdBoss));
	InterfacePtr<IUIDData> of(make, UseDefaultIID());
	InterfacePtr<IClassIDData> which(make, UseDefaultIID());
	if (make == nil || of == nil || which == nil)
		return kFailure;
	of->Set(model);
	which->Set(kRubyAttrStrandBoss);
	return CmdUtils::ProcessCommand(make);
}

ErrorCode Delete(ITextModel* model, ITextModelCmds* cmds, TextIndex at, int32 count, bool& stillThere)
{
	const int32 before = model->TotalLength();
	InterfacePtr<ICommand> out(cmds->DeleteCmd(at, count));
	const ErrorCode result = (out != nil) ? CmdUtils::ProcessCommand(out) : kFailure;
	if (result == kSuccess && model->TotalLength() != before - count)
	{
		stillThere = true;		// Track Changes keeps deleted text in the story
		return kFailure;
	}
	return result;
}

/* One ruby: its flag, its reading and its type - mono over one character, a group over more: a reading in mono over several
   would stand on the first of them. The rest of its look is the text's. */
ErrorCode Put(ITextModelCmds* cmds, TextIndex at, int32 count, const std::u32string& reading, bool oneCharacter)
{
	InterfacePtr<ITextAttrBoolean> on(::CreateObject2<ITextAttrBoolean>(kTARubyAttrBoss));
	InterfacePtr<ITextAttrWideString> said(::CreateObject2<ITextAttrWideString>(kTARubyStringBoss));
	InterfacePtr<ITextAttrBoolean> mono(::CreateObject2<ITextAttrBoolean>(kTAMojiRubyBoss));
	if (on == nil || said == nil || mono == nil)
		return kFailure;
	WideString words;
	for (size_t k = 0; k < reading.size(); ++k)
		words.Append(UTF32TextChar(static_cast<uint32>(reading[k])));
	on->Set(kTrue);
	said->Set(words);
	mono->Set(oneCharacter ? kTrue : kFalse);
	boost::shared_ptr<AttributeBossList> attrs(new AttributeBossList);
	InterfacePtr<IAttrReport> onReport(on, UseDefaultIID()), saidReport(said, UseDefaultIID()), monoReport(mono, UseDefaultIID());
	attrs->ApplyAttribute(onReport);
	attrs->ApplyAttribute(saidReport);
	attrs->ApplyAttribute(monoReport);
	InterfacePtr<ICommand> apply(cmds->ApplyCmd(RangeData(at, at + count), attrs, kCharAttrStrandBoss));
	return (apply != nil) ? CmdUtils::ProcessCommand(apply) : kFailure;
}

/* The marks of one story made ruby, from the last to the first: the places before a mark do not move. */
ErrorCode MakeRuby(ITextModel* model, const std::vector<Found>& found, bool& stillThere)
{
	InterfacePtr<ITextModelCmds> cmds(model, UseDefaultIID());
	if (cmds == nil)
		return kFailure;
	ErrorCode result = kSuccess;
	bool strand = false;
	for (size_t k = found.size(); k-- > 0 && result == kSuccess;)
	{
		const Found& one = found[k];
		if (one.fRuns.empty())
			continue;
		if (!strand)
		{
			strand = true;
			result = NeedStrand(model);
		}
		const KESRubyMarkText::MarkPlace& place = one.fPlace;
		const int32 bar = static_cast<int32>(place.baseStart - place.first);
		if (result == kSuccess)
			result = Delete(model, cmds, static_cast<TextIndex>(place.open), static_cast<int32>(place.close + 1 - place.open), stillThere);
		if (result == kSuccess && bar > 0)
			result = Delete(model, cmds, static_cast<TextIndex>(place.first), bar, stillThere);
		for (size_t r = 0; r < one.fRuns.size() && result == kSuccess; ++r)
			result = Put(cmds, static_cast<TextIndex>(one.fRuns[r].start) - bar, static_cast<int32>(one.fRuns[r].length),
						 one.fRuns[r].reading, one.fRuns[r].oneCharacter);
	}
	return result;
}

/* What was left, at the places it stands at once the rest is ruby. */
void LeftOf(const std::vector<Found>& found, std::vector<Found>& left)
{
	TextIndex gone = 0;
	for (size_t k = 0; k < found.size(); ++k)
	{
		const KESRubyMarkText::MarkPlace& place = found[k].fPlace;
		if (!found[k].fRuns.empty())
		{
			gone += static_cast<TextIndex>((place.close + 1 - place.open) + (place.baseStart - place.first));
			continue;
		}
		left.push_back(found[k]);
		left.back().fAt -= gone;
		left.back().fEnd -= gone;
	}
}

/* The readings a script asks to leave: one, or an array of them. */
bool LeaveOf(IScriptRequestData* data, std::vector<std::u32string>& out, std::string& why)
{
	ScriptData given;
	if (data->ExtractRequestData(p_KESRubyLeave, given) != kSuccess)
		return true;
	ScriptListData list;
	if (given.GetType() != ScriptData::s_list || given.GetList(list) != kSuccess)
	{
		list.clear();
		list.push_back(given);
	}
	for (size_t k = 0; k < list.size(); ++k)
	{
		PMString one;
		if (list[k].GetType() != ScriptData::s_string || list[k].GetPMString(one) != kSuccess)
		{
			why = "leave is the words inside the marks to be left as they are, a string or an array of strings - leave[" + std::to_string(k) + "] is none";
			return false;
		}
		std::u32string words;
		const WideString wide(one);
		for (int32 c = 0; c < wide.CharCount(); ++c)
			words.push_back(static_cast<char32_t>(wide.GetChar(c).GetValue()));
		out.push_back(words);
	}
	return true;
}
}	// anonymous namespace


ErrorCode KESRubyMarks::List(IScriptRequestData* data, IScript* script, std::string& why)
{
	std::vector<Asked> asked;
	if (!AskedOf(script, asked, why))
		return kInvalidParameterError;
	ScriptListData list;
	for (size_t s = 0; s < asked.size(); ++s)
	{
		std::vector<Found> found;
		FindMarks(asked[s], std::vector<std::u32string>(), false, found);
		AppendRows(data, asked[s].fModel, found, list);
	}
	data->AppendReturnData(script, ScriptID(e_KESRubyMarks), ScriptData(list));
	return kSuccess;
}


ErrorCode KESRubyMarks::Make(IScriptRequestData* data, IScript* script, std::string& why)
{
	std::vector<Asked> asked;
	std::vector<std::u32string> leave;
	if (!AskedOf(script, asked, why) || !LeaveOf(data, leave, why))
		return kInvalidParameterError;
	ScriptData given;
	bool16 titlesToo = kFalse;
	if (data->ExtractRequestData(p_KESRubyTitlesToo, given) == kSuccess)
		given.GetBoolean(&titlesToo);

	std::vector<std::vector<Found> > found(asked.size());
	bool any = false;
	for (size_t s = 0; s < asked.size(); ++s)
	{
		FindMarks(asked[s], leave, titlesToo != kFalse, found[s]);
		for (size_t k = 0; k < found[s].size(); ++k)
		{
			if (found[s][k].fRuns.empty())
				continue;
			any = true;
			std::string composer;
			if (!KESRubyText::Drawn(asked[s].fModel, found[s][k].fAt, &composer))
			{
				why = "nothing was changed: the paragraph with \"" + Utf8(found[s][k].fBase) + "\" is set by " + composer
					  + ", which draws no ruby, and the reading would be gone from the page. Set paragraph.composer = \"$ID/HL Composer J\" first (Adobe Japanese Paragraph Composer), for every paragraph with marks";
				return kInvalidParameterError;
			}
		}
	}

	if (any)
	{
		// (Nothing is begun under a set global error - a command processed under one ends in a protective shutdown, CmdUtils.h.)
		if (ErrorUtils::PMGetGlobalErrorCode() != kSuccess)
		{
			why = "InDesign has an error pending from something before this, so no command is run";
			return kFailure;
		}
		IAbortableCmdSeq* const sequence = CmdUtils::BeginAbortableCmdSeq("KESRubyMarks");
		if (sequence == nil)
		{
			why = "InDesign's command sequence could not be begun";
			return kFailure;
		}
		PMString name("Ruby from Marks");
		name.SetTranslatable(kFalse);
		sequence->SetName(name);
		ErrorCode result = kSuccess;
		bool stillThere = false;
		for (size_t s = 0; s < asked.size() && result == kSuccess; ++s)
			result = MakeRuby(asked[s].fModel, found[s], stillThere);
		if (result != kSuccess)
		{
			CmdUtils::AbortCommandSequence(sequence);
			why = stillThere ? std::string("nothing was changed: Track Changes keeps deleted text in the story, so the marks would stay in it - turn it off for the story (story.trackChanges = false)")
							 : "nothing was changed: InDesign did not take a ruby (its error " + std::to_string(static_cast<int>(result)) + ": " + ErrorUtils::PMGetErrorString(result).GetUTF8String() + ")";
			return result;
		}
		CmdUtils::EndCommandSequence(sequence);
	}

	ScriptListData list;
	for (size_t s = 0; s < asked.size(); ++s)
	{
		std::vector<Found> left;
		LeftOf(found[s], left);
		AppendRows(data, asked[s].fModel, left, list);
	}
	data->AppendReturnData(script, ScriptID(e_KESRubyFromMarks), ScriptData(list));
	return kSuccess;
}

// End, KESRubyMarks.cpp.
