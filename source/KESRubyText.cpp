//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  KESRubyText.cpp - see the header
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IAttrReport.h"			// what an attribute is applied as
#include "IComposeScanner.h"		// the way to an attribute's value over a range
#include "IRubyStrand.h"		// IRubyAttrStrand - the file is IRubyStrand.h, the class is not
#include "ITextAttrBoolean.h"		// kTAMojiRubyBoss - per character, or the group
#include "ITextAttrClassID.h"	// kTextAttrComposerBoss - which composer sets a paragraph
#include "ITextAttrWideString.h"	// kTARubyStringBoss - the reading itself
#include "ITextModel.h"
#include "ITextModelCmds.h"		// ClearOverridesCmd

// General includes:
#include "AttributeBossList.h"
#include "CJKID.h"				// kRubyAttrStrandBoss and the ruby attributes
#include "CmdUtils.h"
#include "CreateObject.h"		// CreateObject2 - how an attribute boss is made
#include "TCID.h"				// kJParagraphComposerBoss / kJSingleComposerBoss - the composers that draw ruby
#include "TextAttrID.h"			// kTextAttrComposerBoss
#include "TextID.h"				// kCharAttrStrandBoss
#include "TextIterator.h"
#include "WideString.h"

#include <algorithm>

// Project includes:
#include "KESRubyMarkText.h"	// IsKanji
#include "KESRubyText.h"
#include "KESUtf8.h"

namespace
{

/* AppendUtf8
   One code point onto a UTF-8 string.
   ONE CODE POINT PER CHARACTER, the way InDesign counts text positions (a surrogate pair is one
   TextIndex). KESTextRead states the same rule for the same reason.
*/
void AppendUtf8(std::string& out, int32 cp)
{
	KESUtf8::Append(out, static_cast<unsigned long>(cp));
}

/* AppendWide
   A WideString onto a UTF-8 string. CharCount(), not the deprecated Length().
*/
void AppendWide(std::string& out, const WideString& w)
{
	for (int32 k = 0; k < w.CharCount(); ++k)
		AppendUtf8(out, (int32)w.GetChar(k).GetValue());
}

}	// anonymous namespace


/* HasVisible
   Whether a reading holds anything a person could see.

   A RUBY RUN CAN CARRY A CONTROL CHARACTER AS ITS READING, AND THAT BROKE THE ROUND TRIP.
   Measured 2026-09-03 on a document nobody had hand-edited: inserting a footnote leaves
   RubyFlag="1" on the marker with RubyString="<?AID 0004?>" - InDesign's own spelling for a
   control character - inherited from the text beside it. Nothing is drawn, so a photograph of
   the page can never show it; text_attributes states it outright.
   What it cost: the reading was not empty, so it became a run, and the notation came back with
   an empty <rt></rt> - which the parser then REFUSES. Reading a paragraph and sending it
   straight back was rejected, on a document that had not been touched.
   => AN INVISIBLE READING IS NOT A READING. The SDK's own rule is that an empty RubyString means
     no ruby (IRubyStyle.h:108); this is the same rule applied to what is empty on the page.
*/
bool KESRubyText::HasVisible(const std::string& utf8)
{
	for (size_t i = 0; i < utf8.size(); ++i)
	{
		const unsigned char c = (unsigned char)utf8[i];
		if (c >= 0x20 && c != 0x7F)
			return true;
	}
	return false;
}


/* Clear
   Takes ruby off a range by REMOVING the attributes, not by writing empty ones.

   THE DIFFERENCE IS WHAT IS LEFT BEHIND. Applying an empty reading leaves the attributes
   sitting on the range as overrides - "this text overrides ruby, to nothing" - which the snippet
   then carries, the story diff reports, and the next reader has to interpret. ClearOverridesCmd
   removes the overrides, so the text inherits from its style again, which is what "no ruby here"
   actually means.
   THE OFFICIAL RemoveRuby DOES LESS: SnpPerformTextAttrRuby.cpp:533 only turns kTARubyAttrBoss
    off and leaves the string in place. This is a step cleaner, and it is the step taken after a
    leftover was seen on a footnote marker.
   THE LIST NAMES WHICH ATTRIBUTES TO CLEAR. The values put in it are not applied - only the
    class IDs matter (ITextModelCmds.h:181).
*/
ErrorCode KESRubyText::Clear(ITextModel* model, TextIndex at, int32 len)
{
	if (model == nil || at < 0 || len <= 0 || at + len > model->TotalLength())
		return kFailure;

	// ALL THIRTY, NOT THE THREE THIS TOOL WRITES. The three are all it ever sets, but a
	// document is not written only by this tool: a person who set the ruby's font, size, colour
	// or offset by hand leaves those overrides on the text, and taking the reading away while
	// leaving them is not "no ruby here" - it is "no ruby here, and a set of instructions for
	// ruby that is not there". The list is CJKID.h's own (kCJKPrefix + 44..70 and 177..179), and
	// it matches what SnpPerformTextAttrRuby::ApplyRuby writes.
	// AN EARLIER PLUG-IN DID EXACTLY THIS, and pointed the way here: ClearRubyAttribute
	//  clears all thirty.
	// ONLY THE CLASS ID MATTERS in this list - ClearOverridesCmd removes the overrides NAMED by
	//  it and never reads a value (ITextModelCmds.h:181), which is why these are created straight
	//  as IAttrReport with nothing set on them.
	static const ClassID kRubyAttrs[] =
	{
		kTARubyAttrBoss,			kTARubyStringBoss,			kTAMojiRubyBoss,
		kTARubyOTProBoss,			kTARubyPointSizeBoss,		kTARubyRelativeSizeBoss,
		kTARubyAlignmentBoss,		kTARubyFontUIDBoss,			kTARubyFontStyleBoss,
		kTARubyAdjustParentBoss,	kTARubyXScaleBoss,			kTARubyYScaleBoss,
		kTARubyXOffsetBoss,			kTARubyYOffsetBoss,			kTARubyPositionBoss,
		kTARubyEdgeSpaceBoss,		kTARubyOverhangBoss,		kTARubyOverhangFlagBoss,
		kTARubyAutoScalingBoss,		kTARubyAutoScaleMinBoss,	kTARubyColorBoss,
		kTARubyTintBoss,			kTARubyOverprintBoss,		kTARubyStrokeColorBoss,
		kTARubyStrokeTintBoss,		kTARubyStrokeOverprintBoss,	kTARubyOutlineBoss,
		kTARubyAutoTCYNumDigitsBoss,kTARubyAutoTCYIncludeRomanBoss,
		kTARubyAutoTCYAutoScaleBoss
	};

	boost::shared_ptr<AttributeBossList> attrs(new AttributeBossList);
	if (attrs.get() == nil)
		return kFailure;

	const int kWanted = (int)(sizeof(kRubyAttrs) / sizeof(kRubyAttrs[0]));

	int named = 0;
	for (size_t i = 0; i < sizeof(kRubyAttrs) / sizeof(kRubyAttrs[0]); ++i)
	{
		InterfacePtr<IAttrReport> report(::CreateObject2<IAttrReport>(kRubyAttrs[i]));
		if (report == nil)
			continue;
		attrs->ApplyAttribute(report);
		++named;
	}

	// ALL OF THEM, OR NONE. Skipping a boss that cannot be created would quietly narrow what
	//  "clear the ruby" means - the call would still report success, and one kind of leftover
	//  would survive every removal from then on, on every document. A failure that is said is
	//  worth more than a removal that is almost complete.
	// THE LIST IS CHECKED AGAINST THE OFFICIAL ONE MECHANICALLY, not by eye: the thirty here and
	//  the thirty SnpPerformTextAttrRuby::ApplyRuby writes match in both directions (2026-09-03).
	//  The other nine ruby ClassIDs in CJKID.h are a command, a strand, a paste piece, a disk
	//  page, a VOS object, one marked OBSOLETE, and three older bosses with no user anywhere in
	//  the SDK - none of them an attribute.
	if (named != kWanted)
		return kFailure;

	InterfacePtr<ITextModelCmds> cmds(model, UseDefaultIID());
	if (cmds == nil)
		return kFailure;

	InterfacePtr<ICommand> clear(cmds->ClearOverridesCmd(at, len, attrs, kCharAttrStrandBoss));
	if (clear == nil)
		return kFailure;

	return CmdUtils::ProcessCommand(clear);
}


/* Drawn
   The paragraph's composer, read as SnpTextAttrHelper::GetTextAttribute reads it (IComposeScanner over the range), against
   the two SnpPerformTextAttrRuby.cpp names as "known to compose ruby attributes correctly".
*/
bool KESRubyText::Drawn(ITextModel* model, TextIndex at, std::string* outComposer)
{
	if (outComposer != nil)
		outComposer->clear();
	if (model == nil)
		return true;
	const int32 total = model->TotalLength();
	if (total <= 0)
		return true;
	if (at < 0)
		at = 0;
	if (at >= total)
		at = total - 1;		// the story's last return: its paragraph's
	InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
	if (scanner == nil)
		return true;
	int32 len = 0;
	InterfacePtr<const IAttrReport> report(scanner->QueryAttributeAt(RangeData(at, at + 1), kTextAttrComposerBoss, &len));
	InterfacePtr<const ITextAttrClassID> composer(report, UseDefaultIID());
	if (composer == nil)
		return true;		// not read: nothing claimed
	const ClassID id = composer->Get();
	if (id == kJParagraphComposerBoss || id == kJSingleComposerBoss)
		return true;
	if (outComposer != nil)
	{
		if (id == kParagraphComposerBoss)
			*outComposer = "Adobe Paragraph Composer";
		else if (id == kSingleLineComposerBoss)
			*outComposer = "Adobe Single-line Composer";
		else
			*outComposer = "a composer that is not one of the two Japanese ones";
	}
	return false;
}


/* At
   character.kesRubyOn / kesRubyBase - one character's question, answered as the tool ruby's ScanRubyInto answers it for a
   paragraph: the run the strand reports at `at` (GetRubyRun - its begin may lie before `at`), its reading
   (kTARubyStringBoss over the run), and HasVisible on that reading.
*/
bool KESRubyText::At(ITextModel* model, TextIndex at, std::string& outBaseUtf8)
{
	outBaseUtf8.clear();
	if (model == nil || at < 0 || at >= model->TotalLength())
		return false;
	InterfacePtr<IRubyAttrStrand> strand(
		(IRubyAttrStrand*)model->QueryStrand(kRubyAttrStrandBoss, IRubyAttrStrand::kDefaultIID));
	if (strand == nil)
		return false;			// no ruby strand: no ruby anywhere in this story
	InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
	if (scanner == nil)
		return false;

	int32     len      = 0;
	TextIndex runBegin = at;
	if (!strand->GetRubyRun(at, &len, &runBegin) || len <= 0)
		return false;
	const TextIndex runEnd = at + len;

	InterfacePtr<const IAttrReport> readingAttr(scanner->QueryAttributeAt(at, runEnd, kTARubyStringBoss));
	InterfacePtr<ITextAttrWideString> reading(readingAttr, UseDefaultIID());
	std::string utf8;
	if (reading != nil)
		AppendWide(utf8, reading->Get());
	if (!HasVisible(utf8))
		return false;
	// ON, YET NOT SEEN: rubyFlag stays on under a composer that draws no ruby (2026-12-16: kesRubyOn said true for a ruby
	//  no page showed - a reader sees none, so neither is said here)
	if (!Drawn(model, at, nil))
		return false;

	const TextIndex from = (runBegin >= 0 && runBegin <= at) ? runBegin : at;
	WideString baseText;
	TextIterator it(model, from);
	it.AppendToStringAndIncrement(&baseText, static_cast<int32>(runEnd - from));
	AppendWide(outBaseUtf8, baseText);
	return true;
}


/* OnFirstAlone
   The strand walked run by run, as the tool ruby's ScanRubyInto walks a paragraph, and each run a stretch of one reading at a time. No
   kTAMojiRubyBoss reads as per character, InDesign's own default (KESMissingGlyphs, RubyBase).
*/
void KESRubyText::OnFirstAlone(ITextModel* model, std::vector<RangeData>& out)
{
	out.clear();
	InterfacePtr<IRubyAttrStrand> strand(model != nil ? (IRubyAttrStrand*)model->QueryStrand(kRubyAttrStrandBoss, IRubyAttrStrand::kDefaultIID) : nil);
	InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
	if (strand == nil || scanner == nil)
		return;						// no ruby strand: no ruby anywhere in this story
	const TextIndex end = model->TotalLength();
	for (TextIndex at = 0; at < end; )
	{
		int32 length = 0;
		const bool on = strand->GetRubyRun(at, &length) != kFalse;
		if (length <= 0)
			return;
		const TextIndex to = std::min(at + length, end);
		if (on && to - at > 1)
		{
			InterfacePtr<const IAttrReport> mojiAttr(scanner->QueryAttributeAt(at, to, kTAMojiRubyBoss));
			InterfacePtr<const ITextAttrBoolean> moji(mojiAttr, UseDefaultIID());
			InterfacePtr<const IAttrReport> held(scanner->QueryAttributeAt(at, to, kTARubyStringBoss));
			InterfacePtr<const ITextAttrWideString> reading(held, UseDefaultIID());
			bool parted = (reading == nil || reading->Get().CharCount() < 2);
			for (int32 k = 0; !parted && k < reading->Get().CharCount(); ++k)
			{
				const int32 c = static_cast<int32>(reading->Get().GetChar(k).GetValue());
				parted = c <= 0x20 || c == 0x3000;
			}
			bool kanji = false;
			TextIterator it(model, at + 1);
			for (TextIndex i = at + 1; !kanji && i < to; ++i, ++it)
				kanji = KESRubyMarkText::IsKanji(static_cast<char32_t>((*it).GetValue()));
			if (!parted && kanji && (moji == nil || moji->Get() != kFalse))
				out.push_back(RangeData(at, to));
		}
		at = to;
	}
}

// End, KESRubyText.cpp.
