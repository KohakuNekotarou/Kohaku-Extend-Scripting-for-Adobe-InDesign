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
		{ "entirepath pathpoints smooth curve spline bezier catmull points path",
		  "indesign.path_through([[x, y], ...], corners=[0], closed=False) - the smooth curve THROUGH the points, for item.paths[0].entirePath." },
		{ "compare manuscript proofread docx word difference differences diff original source",
		  "print(indesign.compare_text(story, 'manuscript.docx')) - where a story and its manuscript (.docx, .txt or the text) differ, each with its page." },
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
