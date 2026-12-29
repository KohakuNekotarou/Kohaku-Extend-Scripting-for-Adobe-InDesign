//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign - which page an item stands on, what a shape is called, its label and its name
//  (2026-10-12; the scripting side's since 2026-12-21, the KES split's step 2b).
//
//  What an answer says of the pages a change touched is built on this, on the MCP side: KIDMCPTouchedPagesSay.h.
//
//  MAIN THREAD ONLY - every line reaches the object model.
//
//========================================================================================

#ifndef __KESTouchedPages_h__
#define __KESTouchedPages_h__

#include "UIDRef.h"
#include "CTextEnum.h"			// TextIndex

#include <string>

#include "KESDoor.h"			// KES_API

class ITextModel;

namespace KESTouchedPages
{
	/** A page item's UID -> the page it sits on, or kInvalidUID when it sits on none.

		CALLED INSIDE THE COMMAND INTERCEPTOR (KESCmdWatch), before the command runs: an object a
		 command is about to DELETE cannot be placed afterwards. Also called by the dirty watch, with
		 whatever the database dirtied - a swatch, a style - so nothing is assumed to be a page item.
		TWO ROUTES, another plug-in's shape: ITextUtils::GetPageUIDRef for a text
		 column, IHierarchy + ILayoutUtils::GetOwnerPageUID otherwise - and both answers are checked
		 to be a kPageBoss, because GetOwnerPageUID returns the SPREAD when the item is on no page
		 (ILayoutUtils.h), and the page holding the MAJORITY of the area when it straddles two.
		AN ITEM NOT (YET) UNDER A SPREAD IS ASKED NOTHING: a command can name the object it is about
		 to build, and GetOwnerPageUID walked such a half-built hierarchy into an access violation
		 (2026-09-12). */
	KES_API UID PageOfItem(IDataBase* db, UID uid);

	/** What a frame holds stands where the frame does: the outermost frame a picture, or an item pasted inside, hangs in - or uid itself.
		A picture reaches past its frame, and one in a frame on the pasteboard was said to be on the page its hidden part lies over. */
	KES_API UID OutermostFrame(IDataBase* db, UID uid);

	/** The page the character at `at` of a story is set on - a table cell's, a footnote's or a note's too - or kInvalidUID when it is
		overset or set nowhere. The parcel route (KIDMCPRubyWhere's QueryColumnAt: no composing on to it -
		IFrameList::QueryFrameContaining did, and crashed another plug-in in a new table's first cell); the end of a story leans left.
		Main thread. */
	KES_API UID PageOfText(ITextModel* model, TextIndex at);

	/** "u10e" -> 0x10e: the key KESCmdWatch writes (`"u" << std::hex << uid`), read back. Hex -
		read as decimal it names a different real object. */
	KES_API bool UidFromKey(const std::string& key, UID& out);

	/** What a spline or a group IS to a person, in the scripting DOM's words - "TextFrame", "Group", "GraphicLine",
		"Rectangle", "Oval", "Polygon", "PageItem" - or "" when uid is neither (2026-10-12, the touched report).
		THE DOM'S OWN CLASS (IScript::GetObjectInfo, 2026-12-17): it is kept with the item - a rectangle rounded or
		 plotted into is still a Rectangle - so the path cannot tell it; the path is read only where the DOM names nothing.
		 Main thread. Also called by the command interceptor, on first sight of an object it
		 has placed - the only moment a deleted object can still be asked. */
	KES_API std::string ShapeWord(IDataBase* db, UID uid);

	/** The scripting DOM's class of anything that carries a script object - "Button", "CheckBox", "MultiStateObject" - or "". Main thread. */
	KES_API std::string DomWord(IDataBase* db, UID uid);

	/** The label scripts and the Script Label panel set, or "".
		READ THROUGH IScript, NOT IScriptLabel: a page item carries IScript (which derives from IScriptLabel), and the
		 first live run (2026-10-12) asked IScriptLabel and printed no label for frames a script had labelled T1 and R1.
		 IScript::GetTag() reads the "Label" key (IScriptLabel::kDefaultScriptLabelKey - publiclib CScript.cpp), the
		 same key INX writes as <KeyValuePair Key="Label">; another plug-in's code reads its own key through IScript too. */
	KES_API std::string LabelOf(IDataBase* db, UID uid);

	/** What a person calls a story: the label of the frame it starts in, or "". (2026-11-01: "Story 320: pointSize" named nothing anybody knew. A story's own label is nobody's.) Main thread. */
	KES_API std::string LabelOfStory(IDataBase* db, UID story);

	/** A page item's NAME - pageItem.name, what the Layers panel shows and itemByName() finds - or, for a story, its first
		frame's; "" when it has none. (2026-11-03, the usability round: run_extendscript expect=["A", "R"] for a frame named A and
		a rectangle named R reported both NOT EXPECTED and "nothing of that name touched" - expect knew labels, not names.) */
	KES_API std::string NameOf(IDataBase* db, UID uid);

	/** The page item a story's first frame stands in - its frame's spline, or the path its text runs on - or kInvalidUID (a
		story in no frame, or what is no story). Main thread. */
	KES_API UID HolderOf(IDataBase* db, UID story);
}

#endif // __KESTouchedPages_h__

// End, KESTouchedPages.h.
