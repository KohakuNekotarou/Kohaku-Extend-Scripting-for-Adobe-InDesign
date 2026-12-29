//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES)
//
//  Reading one story's text AND ITS RUBY out of a LIVE document, as paragraphs and runs carrying
//  positions the scripting DOM understands.
//
//  WHY THE TEXT COMES FROM HERE AND NOT FROM THE SNIPPET. The snippet has the text too, and
//  another plug-in reads it from there - but a position counted in the snippet is not a TextIndex. IDML shows
//  a table's cells at the place the table stands, while the text model keeps them PAST THE END of
//  the body text (ITableTextContent.h), so counting through the XML puts every position after a
//  table wrong - and the totals still add up, so a length check cannot catch it. Another plug-in pays for
//  this with ComputedLength / LengthAgrees / CellRunLength and a story it refuses when they
//  disagree. Reading the text model itself is the same question asked where the answer already lives
//  - the BODY only, 0..GetPrimaryStoryThreadSpan(), not 0..TotalLength(): the cells and footnotes past
//  it are threads the scripting DOM does not count (the .cpp says so where it reads; this line said
//  TotalLength until 2026-09-29, which the code never did).
//
//  => what comes out of here can be handed straight to characters.itemByRange().
//
//  THIS IS THE ONLY FILE IN THE STORY DIFF THAT TOUCHES THE SDK, deliberately: the judgement
//  lives in KESStoryDiff, which is tested outside InDesign. Keep this one a reader - if a
//  decision starts to form here, it belongs on the other side of that line.
//
//  @warning READING MUST NOT DIRTY THE DOCUMENT. Both sides of the comparison are documents
//   nobody asked us to change: A is the user's, and B is a copy whose whole value is that it
//   stands exactly one operation behind. The caller holds an IDataBase::SaveRestoreModifiedState
//   - "if it was clean going in, it is clean coming out".
//
//========================================================================================

#ifndef __KESTextRead_h__
#define __KESTextRead_h__

#include <map>
#include <string>
#include <vector>

#include "KESDoor.h"			// KES_API

class AttributeBossList;
class IDataBase;
class IItemStrand;
class ITextModel;

namespace KESTextRead
{
	/** A story's characters as UTF-32 over 0..TotalLength - the WHOLE model, the cells and footnotes past the body
		included, unlike ReadStory: one entry a text index. */
	KES_API void WholeCodePoints(ITextModel* model, std::vector<int32>& into);

	/** Where the body's characters stand in the model, by the DOM's count of them: a table after its first row's character is counted
		once by the DOM and once a row by the model. One past the last character answers the body's end.
		@param characters IN the DOM's numbers. @return as many text indexes, kInvalidTextIndex for one the body does not have. */
	KES_API std::vector<int32> IndexesOf(ITextModel* model, const std::vector<int32>& characters);


	/** What a list of text attributes says about itself - "Size : 18 Q; Tracking : 50" - in InDesign's own words
		(IAttrReport, the API behind Style Options' "Settings" list): the one description the overrides above use, handed
		out for a STYLE's attributes (KIDMCPCallValues, 2026-10-13). "" for nil or an empty list. */
	KES_API std::string DescribeAttributes(IDataBase* db, const AttributeBossList* list);

	/** What an invisible character of a story is - "footnote reference", "page number, auto text or text variable",
		"anchored object" - or nil for a character that is text (or a tab or a paragraph break, which the text shows).
		The text this file hands out shows such a character as one "?" (a table as "#", an anchored object as U+FFFC) to
		keep every position exact; this is how a report says which one came or went (KIDMCPCallValues, 2026-10-13). */
	const char* InvisibleName(int32 cp);

	/** What an invisible character at `at` stands for, by what the text OWNS at that position (IItemStrand) - or
		InvisibleName's word for its code (2026-10-13 in KIDMCPCallValues as OwnedWordAt; here since 2026-10-28, when
		text_attributes chars= asked the same question - one place): an endnote's reference is the same 0x0004 as a
		footnote's, and the U+FEFF a hidden condition leaves is the same as an index marker's and a hyperlink destination's.
		nil for a character that is no invisible one. `items` = the story's kOwnedItemStrandBoss (nil = the code's word). */
	KES_API const char* OwnedName(IItemStrand* items, int32 at, int32 cp);

}

#endif // __KESTextRead_h__

// End, KESTextRead.h.
