//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES)
//
//  See KESTextRead.h for why the text is read from the model rather than from the snippet.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IAttrReport.h"			// what QueryAttributeAt hands back, and what describes an attribute
#include "IAttributeStrand.h"	// GetStyleUID - which paragraph style a run carries
#include "IComposeScanner.h"		// the way to an attribute's value at a position
#include "IHyperlinkSource.h"		// a source's name
#include "IHyperlinkTable.h"		// every source of a document
#include "IHyperlinkTextSourceData.h"	// the story and the range a source stands on
#include "IDocument.h"			// GetDocWorkSpace - where the character style set lives (NoCharacterStyle)
#include "IStyleGroupManager.h"	// GetRootStyleUID - the "[None]" character style
#include "IItemStrand.h"		// what a text position OWNS - the way to a table from its anchor
#include "IObjectModel.h"		// GetIDName - tier two, when an attribute says nothing about itself
#include "IRubyStrand.h"		// IRubyAttrStrand - the file is IRubyStrand.h, the class is not
#include "IStrand.h"				// GetOwningStoryUID - whether a strand is of the endnotes' story
#include "IStyleInfo.h"			// and its name
#include "ITextAttrBreakBeforeMode.h"	// where a page, column or frame break sends the text after it
#include "ITADataPosition.h"		// ITextAttrDataPosition - what a page number marker shows (2026-10-13)
#include "ITableFrame.h"		// GetModelRef - the anchor's frame knows its model
#include "ITableModel.h"		// GetTotalCols / IsAnchor / GetCellSpan
#include "ITextAttrBoolean.h"	// kTAMojiRubyBoss - mono against group
#include "ITextAttrInt16.h"		// NumberHeld
#include "ITextAttrInt32.h"		// NumberHeld
#include "ITextAttrPoint.h"		// where a gradient starts
#include "ITextAttributes.h"		// StylesUnder - what a style holds
#include "ITextAttrWideString.h"	// kTARubyStringBoss - the reading itself
#include "ITextModel.h"
#include "ITextRangeNode.h"		// where a source's range stands
#include "ITextStoryThread.h"		// a cell's text
#include "ITextStoryThreadDict.h"	// a table's, a footnote's, a note's texts and where it is anchored
#include "ITextStoryThreadDictHier.h"	// every one of them in a story
#include "IXMLReferenceData.h"		// MarkerAt - whether an element's end stands at a place
#include "IXMLUtils.h"
#include "IXRefInfoData.h"			// a cross-reference's source, told from a hyperlink's

// General includes:
#include "AttributeBossList.h"	// the overrides on one run, and the way through them
#include "CJKID.h"				// kRubyAttrStrandBoss and the two ruby attributes
#include "TableTypes.h"			// GridAddress, GridSpan, RowRange, ColRange
#include "TablesID.h"			// kTableFrameBoss
#include "TextChar.h"			// kTextChar_CR - the paragraph boundary
#include "TextID.h"				// IID_ICHARSTYLEGROUPMANAGER
#include "TextIterator.h"
#include "UIDRef.h"
#include "Utils.h"
#include "WideString.h"
#include "ConditionalTextID.h"		// kHiddenTextBoss - OwnedName
#include "HyperlinkID.h"			// kHyperlinkTextDestinationMarkerBoss - OwnedName
#include "IndexingID.h"				// kIndexPageEntryBoss - OwnedName
#include "InCopySharedID.h"			// kNoteDataBoss - OwnedName

// Project includes:
#include "KESTextRead.h"
#include "KESUtf8.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <utility>

namespace
{


/* DescribeOverrides
   What one run's overrides say about themselves, as UTF-8.

   THE ATTRIBUTES DESCRIBE THEMSELVES, which is the whole reason this is worth reading in C++
   at all: IAttrReport::AppendDescription is the API behind the "Settings" list in Style Options
   and the tooltip on the "+" beside an overridden style name, so what comes back is the wording
   InDesign already shows the user - localized - instead of an IDML attribute name. It also means
   this file does not have to know what attributes exist: a new one describes itself too.

   THREE TIERS, WRITTEN OUT BECAUSE "NOTHING AT ALL" IS NOT AN ACCEPTABLE ANSWER: some
    attributes append nothing, so fall back to the object model's name for the boss, and then to
    its ClassID in hex. Copied in shape from the official recipe (SnpInspectTextStyles::
    reportAttribute), which exists precisely because the first tier is allowed to stay silent.

   THE LIST IS PASSED BACK IN as the third argument: some attributes cannot format themselves
    without seeing their neighbours (IAttrReport.h says so).
*/
/** Which ruby attributes DescribeOverrides leaves out (2026-10-13). */
enum RubyFilter
{
	kKeepRuby,			///< a style's settings: everything it holds
	kWithoutRubyCore,	///< a run of text: not the reading, the flag nor mono/group - the ruby pass compares those
	kWithoutAnyRuby		///< a run of control markers alone (a footnote's reference): InDesign's own ruby, none of it the user's
};

/** An attribute's number, when it holds a whole one or a flag; empty when it holds something else.
	ONLY FOR ONE THAT DESCRIBES NOTHING OF ITSELF (measured over every attribute that holds one: the stylistic sets, kenten's character
	 set, ruby's flag and three old mojikumi switches - a probe). Two runs are told apart by these
	 words, so without the number stylistic set 2 changed for set 4 read as no change at all. */
std::string NumberHeld(const AttributeBossList* list, int32 n)
{
	char buf[24] = "";
	InterfacePtr<const ITextAttrInt32> wide((const ITextAttrInt32*)list->QueryBossN(n, IID_ITEXTATTRINT32));
	InterfacePtr<const ITextAttrInt16> narrow((const ITextAttrInt16*)list->QueryBossN(n, IID_ITEXTATTRINT16));
	InterfacePtr<const ITextAttrBoolean> flag((const ITextAttrBoolean*)list->QueryBossN(n, IID_ITEXTATTRBOOLEAN));
	if (wide != nil)
		::sprintf(buf, ": %d", (int)wide->Get());
	else if (narrow != nil)
		::sprintf(buf, ": %d", (int)narrow->Get());
	else if (flag != nil)
		::sprintf(buf, ": %s", flag->GetFlag() ? "on" : "off");
	return buf;
}

/** Any ruby attribute (CJKID.h: kTARubyOTProBoss .. kTARubyOutlineBoss, and the three auto tate-chu-yoko ones). */
bool IsRubyAttribute(const ClassID& cls)
{
	const uint32 v = cls.Get();
	return (v >= static_cast<uint32>(kTARubyOTProBoss) && v <= static_cast<uint32>(kTARubyOutlineBoss))
		|| v == static_cast<uint32>(kTARubyAutoTCYNumDigitsBoss) || v == static_cast<uint32>(kTARubyAutoTCYIncludeRomanBoss)
		|| v == static_cast<uint32>(kTARubyAutoTCYAutoScaleBoss);
}

class StylesUnder;

/** What the styles under a run of overrides give, asked for beside what the overrides say of themselves. */
struct Footing
{
	Footing(StylesUnder* styles, UID para, UID chars) : fStyles(styles), fPara(para), fChars(chars) {}

	StylesUnder*	fStyles;
	UID				fPara;		///< the paragraph style; kInvalidUID: the run stands in paragraphs of more than one
	UID				fChars;		///< the character style; kInvalidUID: none
	std::string		fSaid;		///< OUT: a setting for each override, in their order, with the same "; " between
};

std::string UnderOf(const Footing& footing, const ClassID& cls);

/** What one attribute of a list says of itself. */
std::string DescribeOne(IDataBase* db, const AttributeBossList* list, int32 n)
{
	PMString piece;
	const ClassID cls = list->GetClassN(n);
	InterfacePtr<const IAttrReport> report((const IAttrReport*)list->QueryBossN(n, IID_IATTRREPORT));
	if (report != nil)
		report->AppendDescription(&piece, db, list);

	// WHAT A MARKER SHOWS (2026-10-13, the wide sweep): kTextAttrPageNumberTypeBoss describes nothing of itself, and a
	//  text variable put into a story read 'attr added on "?" {+attr 0x1b09+}'. Its value is which of the four things
	//  the character stands for (IDrawingStyle::PositionIndicator, ITADataPosition.h).
	if (piece.CharCount() == 0 && cls == kTextAttrPageNumberTypeBoss)
	{
		InterfacePtr<const ITextAttrDataPosition> position(
			(const ITextAttrDataPosition*)list->QueryBossN(n, IID_ITEXTATTRDATAPOSITION));
		if (position != nil)
		{
			const IDrawingStyle::PositionIndicator v = position->Get();
			piece.Append(v == IDrawingStyle::kDataPosition_ThisPage       ? "marker kind : current page number"
						 : v == IDrawingStyle::kDataPosition_PreviousPage ? "marker kind : previous page number"
						 : v == IDrawingStyle::kDataPosition_NextPage     ? "marker kind : next page number"
						 : v == IDrawingStyle::kDataPosition_TextVariable ? "marker kind : text variable"
																		   : "marker kind : (unknown)");
		}
	}

	// (without its two numbers, a gradient that starts elsewhere read as no change)
	if (piece.CharCount() == 0 && (cls == kTextAttrGradCenterBoss || cls == kTextAttrStrokeGradCenterBoss))
	{
		InterfacePtr<const ITextAttrPoint> start((const ITextAttrPoint*)list->QueryBossN(n, IID_ITEXTATTRPOINT));
		if (start != nil)
		{
			char buf[96];
			::sprintf(buf, "%s: %.6g, %.6g pt", cls == kTextAttrGradCenterBoss ? "gradient start" : "stroke gradient start",
					  ::ToDouble(start->GetPoint().X()), ::ToDouble(start->GetPoint().Y()));
			piece.Append(buf);
		}
	}

	if (piece.CharCount() == 0)
	{
		// Tier two: what the object model calls this boss.
		InterfacePtr<IObjectModel> om(GetExecutionContextSession(), IID_IOBJECTMODEL);
		const char* const name = cls == kStylisticSetsOTFBoss ? "OT stylistic sets"
			: cls == kTAKentenCharacterSetBoss ? "Kenten character set"
			: (om != nil) ? om->GetIDName(kClassIDSpace, cls.Get()) : nil;
		if (name != nil)
			piece.Append(name);
		else
		{
			// Tier three: the number itself. Ugly, and it is still an answer.
			char buf[24];
			::sprintf(buf, "attr 0x%x", (unsigned int)cls.Get());
			piece.Append(buf);
		}
		piece.Append(NumberHeld(list, n).c_str());
	}

	// NOT TRANSLATED AGAIN. The attribute already handed back the user's language; looking
	//  the result up in the string tables is how a short word comes back as something else.
	piece.SetTranslatable(kFalse);

	// THE LEADING "+" IS DROPPED, AND ONLY THAT. Attributes describe themselves the way the
	// override tooltip shows them - " + Size : 24 Q" - where the plus means "this is an
	// override". Everything in this list IS an override, so the marker repeats on every
	// attribute of every entry and says nothing that the words "attr on" have not already
	// said. Measured: three overrides on one run came out as
	//   " + Size : 18 Q;  + Tracking : 50;  + Underline".
	// NOTHING ELSE IS TOUCHED. The rest is InDesign's own wording, in the user's language and
	//  IN THE DOCUMENT'S UNITS (Q here, where the scripting DOM only ever says "24") - and
	//  rewriting any of that would put this tool's words in place of the application's.
	std::string text = piece.GetUTF8String();

	// (InDesign's words for the overprint of an underline, of a strikethrough and of their gaps end at the colon: what each holds goes after it)
	const size_t last = text.find_last_not_of(' ');
	if (last != std::string::npos && text[last] == ':')
	{
		const std::string held = NumberHeld(list, n);
		if (!held.empty())
			text = text.substr(0, last) + held;
	}

	size_t from = 0;
	while (from < text.size() && text[from] == ' ')
		++from;
	if (from < text.size() && text[from] == '+')
	{
		++from;
		while (from < text.size() && text[from] == ' ')
			++from;
	}

	return text.substr(from);
}

std::string DescribeOverrides(IDataBase* db, const AttributeBossList* list, RubyFilter ruby = kWithoutRubyCore, Footing* footing = nil)
{
	std::string out;
	if (list == nil)
		return out;

	const int32 count = list->CountBosses();
	for (int32 n = 0; n < count; ++n)
	{
		const ClassID cls = list->GetClassN(n);
		// RUBY'S READING, ITS FLAG AND MONO/GROUP ARE THE RUBY PASS'S (2026-10-13): applying group ruby read 'ruby added
		//  on "<two kanji>" (group) {+<reading>+}' and then 'attr added on "<two kanji>" {+...; attr 0x422d; attr 0x422e; Ruby Type : Group Ruby+}'.
		//  Ruby's other settings (its size, alignment, colour) stay - nothing else says them.
		if (ruby != kKeepRuby && (cls == kTARubyAttrBoss || cls == kTARubyStringBoss || cls == kTAMojiRubyBoss))
			continue;
		if (ruby == kWithoutAnyRuby && IsRubyAttribute(cls))
			continue;
		if (cls == kTextAttrPageNumberTypeBoss)
		{
			// (a text variable's character is read by name: that it is one of them is said)
			InterfacePtr<const ITextAttrDataPosition> position((const ITextAttrDataPosition*)list->QueryBossN(n, IID_ITEXTATTRDATAPOSITION));
			if (position != nil && position->Get() == IDrawingStyle::kDataPosition_TextVariable)
				continue;
		}

		if (footing != nil)
			footing->fSaid += (out.empty() ? std::string() : std::string("; ")) + UnderOf(*footing, cls);
		if (!out.empty())
			out += "; ";
		out += DescribeOne(db, list, n);
	}

	return out;
}

/** The styles one reading meets, each read once: the setting one gives where a run overrides it, and what a paragraph style holds as one word. */
class StylesUnder
{
public:
	explicit StylesUnder(IDataBase* db) : fDb(db) {}

	/** What the styles give for one attribute, as it describes itself: the character style's before the paragraph style's, each by the
		styles it is based on. "" when none of them holds it - or when the run stands in paragraphs of more than one style. */
	const std::string& Setting(UID para, UID chars, const ClassID& cls)
	{
		std::string& said = fSettings[std::make_pair(std::make_pair(para.Get(), chars.Get()), cls.Get())];
		if (!said.empty() || para == kInvalidUID || fDb == nil)
			return said;
		const UID first[2] = { chars, para };
		for (int32 which = 0; which < 2 && said.empty(); ++which)
		{
			UID style = first[which];
			for (int32 depth = 0; depth < kMostBasedOn && style != kInvalidUID && said.empty(); ++depth)
			{
				InterfacePtr<const ITextAttributes> held(fDb, style, UseDefaultIID());
				const AttributeBossList* const list = (held != nil) ? held->GetBossList() : nil;
				for (int32 n = (list != nil) ? list->CountBosses() - 1 : -1; n >= 0; --n)
					if (list->GetClassN(n) == cls)
					{
						said = DescribeOne(fDb, list, n);
						break;
					}
				style = BasedOn(style);
			}
		}
		return said;
	}

	/** What a paragraph style and those it is based on hold, as one word - the root's own aside (no script edits it). */
	const std::string& Face(UID para)
	{
		std::string& face = fFaces[para.Get()];
		if (!face.empty() || para == kInvalidUID || fDb == nil)
			return face;
		std::string held;
		UID style = para;
		for (int32 depth = 0; depth < kMostBasedOn && style != kInvalidUID; ++depth)
		{
			const UID under = BasedOn(style);
			if (under != kInvalidUID)
			{
				InterfacePtr<const ITextAttributes> own(fDb, style, UseDefaultIID());
				if (own != nil)
					held += DescribeOverrides(fDb, own->GetBossList(), kKeepRuby) + "\n";
			}
			style = under;
		}
		char word[24];
		::sprintf(word, "%016llx", static_cast<unsigned long long>(std::hash<std::string>()(held)));
		face = word;
		return face;
	}

private:
	enum { kMostBasedOn = 64 };

	UID BasedOn(UID style) const
	{
		InterfacePtr<const IStyleInfo> info(fDb, style, UseDefaultIID());
		return (info != nil) ? info->GetBasedOn() : kInvalidUID;
	}

	IDataBase* const														fDb;
	std::map<std::pair<std::pair<uint32, uint32>, uint32>, std::string>		fSettings;
	std::map<uint32, std::string>											fFaces;
};

std::string UnderOf(const Footing& footing, const ClassID& cls)
{
	return (footing.fStyles != nil) ? footing.fStyles->Setting(footing.fPara, footing.fChars, cls) : std::string();
}


}	// anonymous namespace


/* WholeCodePoints
*/
void KESTextRead::WholeCodePoints(ITextModel* model, std::vector<int32>& into)
{
	into.clear();
	if (model == nil)
		return;
	const int32 n = model->TotalLength();
	into.reserve(n);
	TextIterator it(model, 0);
	for (int32 i = 0; i < n; ++i, ++it)
		into.push_back(static_cast<int32>((*it).GetValue()));
}


std::vector<int32> KESTextRead::IndexesOf(ITextModel* model, const std::vector<int32>& characters)
{
	std::vector<int32> out(characters.size(), kInvalidTextIndex);
	const int32 most = characters.empty() ? -1 : *std::max_element(characters.begin(), characters.end());
	if (model == nil || most < 0)
		return out;
	std::multimap<int32, size_t> wanted;		// the DOM's number -> which of characters it is
	for (size_t i = 0; i < characters.size(); ++i)
		wanted.insert(std::make_pair(characters[i], i));
	const TextIndex end = model->GetPrimaryStoryThreadSpan();
	TextIterator it(model, 0);
	int32 number = 0;
	for (TextIndex at = 0; at <= end && number <= most; ++at)
	{
		if (at < end && (*it).GetValue() == static_cast<uint32>(kTextChar_TableContinued))
		{
			++it;
			continue;
		}
		const std::pair<std::multimap<int32, size_t>::const_iterator, std::multimap<int32, size_t>::const_iterator> here = wanted.equal_range(number);
		for (std::multimap<int32, size_t>::const_iterator w = here.first; w != here.second; ++w)
			out[w->second] = at;
		++number;
		if (at < end)
			++it;
	}
	return out;
}




/* DescribeAttributes
*/
std::string KESTextRead::DescribeAttributes(IDataBase* db, const AttributeBossList* list)
{
	return DescribeOverrides(db, list, kKeepRuby);		// a style's settings: all of them
}


/* InvisibleName
   THE "?" OF A DIFF, NAMED (2026-10-13, the wide sweep): a footnote and a text variable put into a story each read
   "{+?+}", and which one it was had to be remembered by the reader. The names are TextChar.h's, in the words of the
   Type menu where it has them; 0x18 is three things at once (kTextChar_PageNumber and kTextChar_AutoText share it), and
   saying all three is the honest answer - the marker's own attribute ("marker kind", DescribeOverrides) says which.
   kTextChar_TableContinued answers nil: ReadParas skips it, as the DOM does, and a table holds one for every row but
    the last - counted, a row added would read as a character added.
*/
const char* KESTextRead::InvisibleName(int32 cp)
{
	switch (cp)
	{
		case kTextChar_TableContinued:				return nil;
		case kTextChar_BreakRunInStyle:				return "end nested style here";
		case kTextChar_FootnoteMarker:				return "footnote reference";
		case kTextChar_EndnoteMarker:				return "endnote reference";
		case kTextChar_IndentToHere:				return "indent to here";
		case kTextChar_RightAlignedTab:				return "right indent tab";
		case kTextChar_LF:							return "forced line break";
		case kTextChar_Table:						return "table";
		case kTextChar_PageNumber:					return "page number, auto text or text variable";
		case kTextChar_SectionName:					return "section marker";
		case kTextChar_NonRomanSpecialGlyph:		return "special glyph";
		case kTextChar_ObjectReplacementCharacter:	return "anchored object";
		case kTextChar_ZeroSpaceNoBreak:			return "XML tag's mark, or a zero-width no-break space (U+FEFF)";
		default:									break;
	}
	return (cp < 0x20 && cp != kTextChar_Tab && cp != kTextChar_CR) ? "control character" : nil;
}


const char* KESTextRead::OwnedName(IItemStrand* items, int32 at, int32 cp)
{
	const char* const generic = InvisibleName(cp);
	if (generic == nil || items == nil)
		return generic;
	if (cp != kTextChar_FootnoteMarker && cp != kTextChar_ZeroSpaceNoBreak && cp != kTextChar_ObjectReplacementCharacter
		&& cp != kTextChar_PageNumber)
		return generic;
	const int32 count = items->CountOwnedItems(static_cast<TextIndex>(at));
	for (int32 n = 0; n < count; ++n)
	{
		ClassID cls = kInvalidClass;
		(void)items->GetNthOwnedUID(static_cast<TextIndex>(at), n, &cls);
		if (cls == kEndnoteAnchorBoss)						return "endnote reference";
		if (cls == kFootnoteReferenceBoss)					return "footnote reference";
		if (cls == kHiddenTextBoss)							return "hidden text (a hidden condition's place)";
		if (cls == kIndexPageEntryBoss)						return "index marker";
		if (cls == kHyperlinkTextDestinationMarkerBoss)		return "hyperlink destination";
		if (cls == kInlineBoss)								return "anchored object";
		if (cls == kCalculatedTextVariableBoss)				return "text variable";
		if (cls == kNoteDataBoss)							return "note";
	}
	// Nothing stands there: a note's own number, in front of its text - and, in the story of the endnotes, the two marks each of them stands between.
	if (count > 0 || (cp != kTextChar_FootnoteMarker && cp != kTextChar_ZeroSpaceNoBreak))
		return generic;
	InterfacePtr<const IStrand> strand(items, UseDefaultIID());
	InterfacePtr<ITextModel> story((strand != nil) ? ::GetDataBase(items) : nil, (strand != nil) ? strand->GetOwningStoryUID() : kInvalidUID, UseDefaultIID());
	const bool ofEndnotes = story != nil && ::GetClass(story) == kEndnoteStoryBoss;
	if (cp == kTextChar_FootnoteMarker)
		return ofEndnotes ? "endnote number" : "footnote number";
	if (!ofEndnotes)
		return generic;
	const int32 next = (at + 1 < story->TotalLength()) ? static_cast<int32>((*TextIterator(story, static_cast<TextIndex>(at) + 1)).GetValue()) : kTextChar_CR;
	return (next == kTextChar_FootnoteMarker) ? "endnote start" : (next == kTextChar_CR) ? "endnote end" : generic;
}

// End, KESTextRead.cpp.
