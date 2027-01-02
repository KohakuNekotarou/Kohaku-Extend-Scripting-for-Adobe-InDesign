//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - what the module indesign has beside the DOM, found by dom.
//
//========================================================================================

#pragma once
#ifndef __KESDomPython_h__
#define __KESDomPython_h__

#include <string>
#include <vector>

#include "KESDomTraps.h"		// Words, Holds

/** THE PYTHON MODULE'S OWN FUNCTIONS, FOUND BY THE NEED (2026-12-26). They are no part of the DOM, so dom's lists do not have them, and only
	help(indesign) told of them: a script wrote its own table of units beside indesign.convert. dom adds the lines that belong to the words
	asked for; find="python" adds them all.
	A function added to python/indesign.py gets its line here. */
namespace KESDomPython
{

struct Entry
{
	const char* fWords;		// the words of the need, and ExtendScript's name for it, lower case
	const char* fText;
};

inline const std::vector<Entry>& All()
{
	static const std::vector<Entry> kAll = {
		{ "convert unit units unitvalue millimeters millimetres inches picas points ciceros length measurement",
		  "indesign.convert(10, 'mm') - a length in points, as InDesign converts it; convert('1p6'), convert(1, 'in', 'mm'), q and ha too." },
		{ "xml update updatexml importxml reimport refresh sync data newdata structure merge changed xmlelement",
		  "indesign.update_xml(doc, 'new.xml', old='first.xml') - new XML data into a document that was made from XML: only what differs, so what was "
		  "changed by hand stays. It lists (new, gone, changed, moved, conflicts); apply=True does it, one undo step, read back. In run_python." },
		{ "overset overflow overflows flow autoflow thread nexttextframe addpages pages reflow",
		  "indesign.flow(frame) - text that does not fit goes on: the next page with nothing on it, else pages added, each with a frame like the last one threaded to it; "
		  "the frames made, one undo step." },
		{ "widow orphan widows orphans copyfit copyfitting lone alone line tracking keepfirstlines keeplastlines keeplinestogether",
		  "print(indesign.mend_lone_lines(story)) - no line of a paragraph stands alone at the foot or the head of a page: a whole paragraph is tracked, by as little as does it "
		  "(most=20); it says which, and what still stands alone. Last of all, one undo step." },
		{ "bleed bleeds documentbleedtopoffset documentbleedbottomoffset documentbleedinsideorleftoffset documentbleedoutsideorrightoffset trim edge print printer kesshortbleeds",
		  "print(indesign.extend_bleeds(doc)) - what stops at the trim or short of the bleed is run out to it (pictures enlarged by as little as reaches, a coloured text box's "
		  "words where they are); a document with no bleed is given 3 mm, bleed='5mm' sets another; it says what it left and why. One undo step." },
		{ "vertical margins marginpreferences primarytextframe framegrid griddata righttoleft pagebinding typearea",
		  "frame = indesign.type_area(doc, 'Body', characters=42, lines=18, vertical=True, top=None, inside=None) - a page made from characters by lines of a paragraph "
		  "style: the parent's margins and primary text frame, bound on the right when vertical; then frame.contents = text; indesign.flow(frame)." },
		{ "book books bookcontents bookcontent chapter chapters indb every document documents files folder batch save close all",
		  "print(indesign.each_chapter(book, fix, save=True)) - fix(document) in every chapter, closed ones too: opened with no window, saved when it changed, closed; the "
		  "answer is a summary. Without save it only tries. references=True: contents, index and cross-references after it. A list of .indd files does too." },
		{ "find search where occurrences count findtext findwhat book chapters every document grep contains stands mentions",
		  "print(indesign.find_text(book, 'a name')) - where a text stands in every chapter of a book (or a document, a list of files), nothing changed: how many in which "
		  "chapter, inside which longer words, where it is written otherwise, and what says it and is no text (file information, variables, bookmarks). Several at "
		  "once, each chapter opened once: find_text(book, ['a', 'b'])." },
		{ "find change replace findtext changetext findtextpreferences changetextpreferences findwhat changeto findchangetextoptions rename substitute footnotes master parent locked hidden",
		  "print(indesign.change_text(document, 'old name', 'new name', locked=False)) - a text changed wherever it stands: tables, footnotes, parent pages, hidden layers; "
		  "it says how many in what, what a lock kept, and a section marker, variable or index topic that still says it. The person's Find/Change settings stay theirs." },
		{ "data merge datamerge datamergeproperties datamergefields datamergetextplaceholders datamergeimageplaceholders datamergeqrcodeplaceholders selectdatasource placeholder "
		  "placeholders field fields csv list card cards badge label qr code",
		  "print(indesign.merge_fields(doc, 'list.csv', {'Sample Person': '<<First name>> <<Last name>>', picture_frame: '<<Photo>>', code_frame: '<<Link>>'})) - a page set "
		  "with sample words made the design of a data merge: each place takes its fields and looks as its first character did. One undo step." },
		{ "data merge mergerecords datamergeoptions datamergepreferences datamergepreference records record csv list card cards badge label again update hand changes check",
		  "print(indesign.merge_records(doc, to='cards.indd')) - the merge, every card held against its record (words, text that does not fit, pictures, QR codes). "
		  "trial=True: made, read and closed again. keep=True: what was changed by hand in the cards of the merge before goes into the new ones, and what could not "
		  "is listed; which records are new, gone or changed, too." },
		{ "entirepath pathpoints smooth curve spline bezier catmull points path",
		  "indesign.path_through([[x, y], ...], corners=[0], closed=False) - the smooth curve THROUGH the points, for item.paths[0].entirePath." },
		{ "compare manuscript proofread docx word difference differences diff original source",
		  "print(indesign.compare_text(story, 'manuscript.docx')) - where a story and its manuscript (.docx, .txt or the text) differ, each with its page." },
		{ "pdf link links button buttons bookmark bookmarks hyperlink hyperlinks form field press audit check kesreadpdf",
		  "print(indesign.pdf_links('guide.pdf')) - what can be pressed in a finished PDF, a line for each link, button, form field and bookmark: its words, where it "
		  "goes or what a press does, whether it is printed; first what leads nowhere." },
		{ "place word docx import formula formulas equation equations math maths mathml omml style styles paragraphstyle map mapping house normal heading wordrtfimportpreference",
		  "print(indesign.place_word(frame, 'manuscript.docx', {'Normal': 'Body', 'Heading 1': 'Head'})) - a Word file placed in the document's OWN styles: Word's go, "
		  "with the colours that came with them, bold and italic stay - and WITH its formulas, each one InDesign can edit, which place() leaves out without a word. One undo step." },
		{ "formula formulas equation mathml math black print rgb cmyk overprint",
		  "indesign.draw_formulas(document) - every formula drawn as plain shapes in its text's colour, for print: InDesign draws them in RGB. In a copy: they cannot "
		  "be edited afterwards." },
		{ "everyitem bulk table many slow fast speed values",
		  "indesign.read(page.rectangles, 'label', 'geometricBounds', 'fillColor.name') - a row for each object, one request for each name: "
		  "for many objects much faster than a loop." },
		{ "undo undostep undomode undomodes entirescript",
		  "with indesign.undo_step('Number the pages'): ... - one undo step, taken back whole when the block raises." },
		{ "dialog opendialog savedialog folderdialog selectdialog opendlg savedlg choose filedialog",
		  "indesign.open_dialog(prompt, filter, multiple, folder), save_dialog(prompt, filter, folder, name), folder_dialog(prompt, folder) - the "
		  "person chooses; a pathlib.Path, None when they cancel. alert, confirm and prompt are there without an import." },
		{ "testing testdocument trial scratch sample",
		  "indesign.new_test_document(pages=1, facing=False, width=None, height=None, window=True) - a document to test with: every unit in points, "
		  "the ruler's origin on each page, the layout grid hidden. Close it yourself." },
		{ "session targetengine persistent global engine remember",
		  "indesign.session.count = 1 - a name kept for as long as InDesign runs, across runs of a Scripts panel .py." },
		{ "tostring string esstr number format",
		  "indesign.es_str(value) - the text ExtendScript's String(value) gives (14, true, null, an enumerator's word)." },
		{ "locale language presets",
		  "indesign.locale - ExtendScript's $.locale ('ja_JP')." },
		{ "eventlistener addeventlistener eventlisteners listener events",
		  "a Python function is a listener: doc.addEventListener('afterSave', function) - called with the event for as long as Python runs." }
	};
	return kAll;
}

/** The lines that belong to the words asked for; "" for none. */
inline std::string For(const std::string& find)
{
	const size_t kMost = 2;
	const std::vector<std::string> words = KESDomTraps::Words(find, 4);
	const bool all = words.size() == 1 && words[0] == "python";
	std::string out;
	size_t shown = 0;
	for (size_t i = 0; i < All().size() && (all || shown < kMost); ++i)
	{
		if (!all && !KESDomTraps::Holds(All()[i].fWords, words, true))
			continue;
		++shown;
		out += std::string(out.empty() ? "\nIN PYTHON, BESIDE THE DOM (help(indesign) has the rest):\n" : "") + "  - " + All()[i].fText + "\n";
	}
	return out;
}

}	// namespace KESDomPython

#endif // __KESDomPython_h__
