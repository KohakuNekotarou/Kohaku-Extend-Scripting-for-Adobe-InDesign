//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - where InDesign's own scripting does something else than its help or its name says.
//
//========================================================================================

#pragma once
#ifndef __KESDomTraps_h__
#define __KESDomTraps_h__

#include <cctype>
#include <string>
#include <vector>

/** A SHELF OF WHAT CATCHES A SCRIPT, FOUND BY THE NAME ASKED ABOUT OR BY THE SYMPTOM (2026-12-26). Asked for by an AI at the end of a long
	trial: what it lost time on stood in no help text, and it had no way to know that somebody had measured it already. dom adds the lines
	that belong to what was asked - an object, a member, a word of the symptom - and find="traps" lists them all.
	ONLY WHAT WAS MEASURED on a live InDesign stands here (21.x), with the way round it; a guess does not. */
namespace KESDomTraps
{

struct Trap
{
	const char* fObjects;	// the objects it is about
	const char* fWords;		// the members and the words of the symptom, lower case
	const char* fText;
};

inline const std::vector<Trap>& All()
{
	static const std::vector<Trap> kAll = {
		{ "pageitem rectangle textframe oval polygon graphicline group objectstyle paragraphstyle hyperlinktextsource footnoteoption text", "appliedobjectstyle bulletscharacterstyle "
		  "numberingcharacterstyle footnotemarkerstyle appliedcharacterstyle appliedconditions kinsokuset mojikumi string name silently ignored",
		  "some properties take the object itself and drop a name without an error: item.appliedObjectStyle = 'Picture' changes nothing (give "
		  "doc.objectStyles.itemByName('Picture')); appliedConditions = ['Draft'] takes all conditions off; bulletsCharacterStyle, numberingCharacterStyle, "
		  "footnoteMarkerStyle and hyperlinkTextSource.appliedCharacterStyle read [None] after a name there is none of (the last after any name); "
		  "kinsokuSet and mojikumi read NOTHING - write KinsokuSet.HARD_KINSOKU. run_python takes the names there, and refuses one there is none of." },
		{ "textwrappreference pageitem rectangle textframe oval polygon group", "textwrapoffset textwrapmode wrap runaround standoff",
		  "textWrapPreferences.textWrapOffset wants [top, left, bottom, right] round a box (BOUNDING_BOX_TEXT_WRAP, JUMP_OBJECT_TEXT_WRAP) and one length "
		  "round a shape (CONTOUR); set while textWrapMode is NONE it is dropped without an error - the mode first." },
		{ "text paragraph story textstylerange footnote", "appliedparagraphstyle applyparagraphstyle overrides superscript italic lost footnote number",
		  "text.appliedParagraphStyle = style takes off every setting of the text itself - bold and italic words, the superscript of a footnote's number, "
		  "which then stands full size on the line. text.applyParagraphStyle(style, false) keeps them (true, and clearOverrides(), take them off too)." },
		{ "document tocstyle tocstyleentry tocstyleentries", "createtoc separator contents page number entry tab",
		  "A TOCStyleEntry a script adds has separator \"\" (the dialog's has a tab): the page numbers stand against the words, \"Lines12\" - "
		  "entry.separator = \"^t\", and a right tab in its formatStyle." },
		{ "document tocstyle tocstyleentry", "createtoc placepoint contents",
		  "createTOC's placePoint is [x, y] - across first, unlike geometricBounds - in the ruler's units, on the spread of the window in front "
		  "(no window: the first spread), so show the page first: app.activeWindow.activePage = page. A point off the paper leaves the story in no frame. "
		  "A contents of a whole book needs the book handed to it, createTOC(style, replacing, book, placePoint): includeBookDocuments alone gives an empty one." },
		{ "book bookcontent", "bookcontents chapter chapters",
		  "bookContents.add(file, at) puts the chapter AFTER the chapter of that index: 0 is second place; left out or -1 is the end. To have it "
		  "first, add it, then bookContents[i].move(LocationOptions.AT_BEGINNING)." },
		{ "document book pdfexportpreference pdfexportpreset", "exportfile pdf preset pagerange settings",
		  "exportFile with a PDF preset still takes pageRange, viewPDF and useSecurity from app.pdfExportPreferences - a range an export before it "
		  "left there writes those pages alone - and leaves the preset's values in them. kesExportPDF(file, {pageRange: \"1-3\"}, preset) takes the "
		  "settings of one export and puts everything back." },
		{ "application font", "fonts itembyname isvalid status missing installed",
		  "app.fonts.itemByName(name).isValid is true for a font that is not there: ask .status == FontStatus.INSTALLED." },
		{ "cell table row column", "overflows overset overflow",
		  "cell.overflows read right after an edit of the same script can be the answer from before it: document.recompose() first." },
		{ "textframepreference textframe objectstyle", "column rule columnrule line between columns columnruleoffset columnrulestrokewidth",
		  "The line between a frame's columns needs columnRuleOverride = true first; its columnRuleOffset, columnRuleTopInset, columnRuleBottomInset and "
		  "columnRuleStrokeWidth are points whatever the rulers or units= say (3 mm is 8.504)." },
		{ "table cell row", "contents overset overflow empty missing",
		  "A row that stands in no frame - its table runs past the last one - reads cell.contents as \"\": cell.texts[0].contents has the words." },
		{ "document textframe", "overflows overset overflow anchored inline textframes",
		  "document.textFrames leaves out the frames anchored in text; document.allPageItems has them." },
		{ "story", "textstyleranges paragraphs lines footnotes cells",
		  "story.paragraphs, .lines and .textStyleRanges hold the body alone: the text of table cells is story.tables[i].cells[j].texts[0], of "
		  "footnotes story.footnotes[i].texts[0]. textVariableInstances and hiddenTexts reach into both." },
		{ "text story paragraph crossreferencesource paragraphdestination", "move duplicate remove section chapter reference",
		  "text.move() into another document cuts in the wrong place when a cross-reference before it goes to it: the reference is rewritten as its "
		  "target leaves, and what is deleted was counted before that. text.duplicate(LocationOptions.AT_END, story) instead, then find the text again and "
		  "remove() it." },
		{ "story footnote hiddentext textvariableinstance", "storyoffset",
		  "storyOffset.index counts within storyOffset.parent - a Story, a Cell or a Footnote: read parent.characters[index], not story.characters[index]." },
		{ "story table condition hiddentext", "hidden conditional condition conditions",
		  "a table under a hidden condition leaves story.tables: until the condition is shown it is in story.hiddenTexts[i].texts[0].tables." },
		{ "page spread layer masterspread pageitem", "pageitems stacking order front behind above below bringtofront sendtoback",
		  "pageItems is grouped by kind, and an item's index counts within its kind; the stacking order is allPageItems, the front one first (compare "
		  "items of one parent). To put one just in front of another, item.bringToFront(other); just behind it, item.sendToBack(other) - "
		  "move(LocationOptions.AFTER, other) moves its place on the page, not its order." },
		{ "textframe story page document", "overflows overset overflow pages fit flow autoflow thread nexttextframe",
		  "text that does not fit gets no page by itself: in Python indesign.flow(frame) carries it on to the next page with nothing on it, else to pages "
		  "it adds, each with a frame like the last one threaded to it." },
		{ "path pageitem graphicline polygon pathpoint", "entirepath pathpoints smooth curve curves spline bezier through",
		  "entirePath draws straight lines through bare [x, y] points. The smooth curve through them, in Python: "
		  "item.paths[0].entirePath = indesign.path_through(points, corners=[0], closed=False)." },
		{ "pageitem masterspread page rectangle textframe", "override shifted shift",
		  "item.override(page) can stand off by the translation of page.masterPageTransform (after the page size was changed, for one): "
		  "item.kesOverride(page) places it as the Pages panel does." },
		{ "pageitem rectangle textframe polygon oval image", "geometricbounds visiblebounds rotated rotationangle width height size",
		  "geometricBounds of a turned item is the box around it. Its own width and height are the distances between corners: resolve([[x, y], "
		  "BoundingBoxLimits.GEOMETRIC_PATH_BOUNDS, CoordinateSpaces.INNER_COORDINATES], CoordinateSpaces.PASTEBOARD_COORDINATES) for [0, 0], [1, 0], [0, 1] - "
		  "in points whatever the ruler." },
		{ "textframe pageitem rectangle", "fit frame_to_content fitoptions proportionally height",
		  "fit(FitOptions.FRAME_TO_CONTENT) leaves a text frame as it is when its lines were not composed since the edit (story.recompose() first), and "
		  "makes it narrower too when every line is short; fit(PROPORTIONALLY) stands a picture in the middle of a taller frame. In Python "
		  "indesign.fit_height(frame, below=other, gap=8) makes a frame as tall as its text, or as its picture at the frame's width, its top kept." },
		{ "pageitem rectangle textframe group polygon oval graphicline", "resize transform scale scaling horizontalscale verticalscale shrink enlarge smaller larger",
		  "resize() changes the frame or the path alone, a group's items too: the type, the stroke and the picture inside keep their size. To scale "
		  "all of it, item.transform(CoordinateSpaces.PASTEBOARD_COORDINATES, AnchorPoint.CENTER_ANCHOR, app.transformationMatrices.add("
		  "{horizontalScaleFactor: 0.5, verticalScaleFactor: 0.5})): 24 pt type becomes 12, a 4 pt line 2. horizontalScale and verticalScale set one "
		  "after the other scale the stroke twice (4 to 1)." },
		{ "findtextpreference findgreppreference changetextpreference changegreppreference", "pointsize leading",
		  "a size in the find and change preferences is in the APPLICATION's type unit (app.viewPreferences.textSizeMeasurementUnits); a text's own "
		  "pointSize is in its document's: the same 5 pt can read as 7.06 and 5." },
		{ "findobjectpreference changeobjectpreference application", "fillcolor strokecolor findobject",
		  "findObjectPreferences.fillColor (strokeColor) takes the NAME of a swatch the application's own list holds (app.swatches): a Color object and "
		  "a colour of the document's alone are refused. By a document's colour: go through doc.allPageItems and compare item.fillColor.name." },
		{ "viewpreference pageitem rectangle graphicline", "strokeweight strokemeasurementunits thickness",
		  "strokeWeight is in viewPreferences.strokeMeasurementUnits, which the ruler's units do not change." },
		{ "application selection", "select selection locked",
		  "app.select([...]) leaves out without a word what cannot be selected with the rest - a locked item, a group beside an anchored item: read "
		  "app.selection after it." },
		{ "document layoutwindow", "layoutwindows activewindow",
		  "layoutWindows[0] is the active window, so the order changes as windows come to the front: keep the window, not its number." },
		{ "text font character paragraph paragraphstyle characterstyle", "composite compositefont compositefonts",
		  "a composite font is applied as the font named '<its name>\\tRegular' of app.fonts, which lists a new one some 40 s after it was made; its "
		  "name alone is refused. !! A font's name that ends in its tab (an empty style, 'Mix\\t') ENDS InDesign when it is set as appliedFont." },
		{ "textframe story storypreference griddatainformation namedgrid", "framegrid framegrids frametype griddata storygriddata grid genko cells",
		  "a frame grid is made of a text frame, in every language version, by app.kesSetIdmlValue(story, 'StoryPreference/FrameType', "
		  "'FrameGridType') ('TextFrameType': plain again); the frame shrinks to whole cells at once and at each change of them. The cells are the "
		  "STORY's: story.gridData.appliedFont (the family alone, a string), fontStyle, pointSize, characterAki, lineAki (textFrame.gridData is refused as not applicable). The text keeps "
		  "its own font and size: set those to gridData's, and gridAlignment to GridAlignment.ALIGN_EM_CENTER." },
		{ "document mathobject", "createfrommathml mathml mathobjects appliedmathmlfontsize appliedmathmlswatch appliedmathmlrgbcolor formula equation",
		  "document.createFromMathML makes the formula at 10 pt in black whatever document.appliedMathMLFontSize and the like say: set them on the "
		  "mathObject it returns. It is given the page, the layer and the point too, and stands in a rectangle of its own." },
		{ "page spread", "contentplace placepoint linkpageitems linked copy",
		  "contentPlace reads its placePoint on the spread of the item it copies: onto another spread the copy lands off by the distance between the "
		  "two, often off the page. Move it after: copy.move(to=[x, y]). placeAndLink, for a story, and place are right." },
		{ "tablestyle", "tablestyles headerregionsameasbodyregion footerregionsameasbodyregion leftcolumnregionsameasbodyregion rightcolumnregionsameasbodyregion regioncellstyle",
		  "a table style's ...RegionSameAsBodyRegion is refused whatever it is set to (InDesign error 46600): give the region its cell style alone - "
		  "headerRegionCellStyle, footerRegionCellStyle, leftColumnRegionCellStyle, rightColumnRegionCellStyle - and it stands apart from the body's." },
		{ "link", "links outofdate modified status update",
		  "link.status follows a change of the file on disk by itself, but only after some 10 seconds." },
		{ "document xmlelement dtd xmlimportpreference", "validate validation dtds importdtd importxml doctype valid removeunmatchedexisting",
		  "xmlElement.validate() with no DTD in the document answers an empty list, as for a valid one: read document.dtds.count() first. importXML(file) "
		  "brings in the DTD its DOCTYPE names - and with xmlImportPreferences.removeUnmatchedExisting = true an XML without a DOCTYPE takes out the DTD "
		  "that is there: importDtd(file) again after it. importDtd takes the FIRST element the DTD declares for the root ('Root element tag does "
		  "not match'): declare the root first, or let an XML's own DOCTYPE bring the DTD in." },
		{ "textframe textframepreference spread page story", "column columns textcolumncount textcolumngutter nexttextframe previoustextframe threaded",
		  "a text in columns is ONE frame with textFramePreferences.textColumnCount = 2 and .textColumnGutter, not two frames side by side threaded "
		  "together: a heading across the columns (spanColumnType) and balanced columns (verticalBalanceColumns) work inside one frame only. nextTextFrame "
		  "takes the text to the next page." },
		{ "document xmlelement dtd xmlimportpreference", "validate validation validationerror validationerrors",
		  "ValidationErrors have .errorMessage and .element. One mistake is reported more than once - a misplaced element on the elements after it, an id "
		  "used twice on both - and with no line number: look for the first cause. app.kesValidateXML(file) says each with its file and line." },
		{ "document dtd xmlimportpreference", "public external entity entities doctype importxml importdtd",
		  "importXML reads a DTD in parts (PUBLIC identifiers, relative paths) where each part stands beside the file that names it, or beside the XML; one "
		  "that is nowhere raises a dialog." },
		{ "document xmlimportpreference xmlexportpreference", "xslt transform allowtransform transformfilename stylesheet xsl",
		  "a style sheet runs as XML comes in - XSLT 3.0 too - with xmlImportPreferences.allowTransform = true, .transformFilename = File(...), then "
		  "importXML; as it goes out, XSLT 1.0 only. app.kesXSLT(xml, xsl) transforms a file or a text, 3.0. In InDesign's own 1.0 a style "
		  "sheet that sorts text (xsl:sort without data-type='number') stops at the dialog 'International sorting unavailable on this system': OK goes "
		  "on, and the order comes out right. Two xsl:key of one name are refused there ('Duplicate key'): with version='3.0' the sheet runs in the "
		  "newer engine, which takes them." },
		{ "document xmlelement story xmlexportpreference", "exportfile export xml footnote footnotes anchored numbering conditional hidden missing lost",
		  "the XML export leaves out without a word, even inside a tagged story: the text of footnotes, the words of an anchored frame that has no tag, "
		  "automatic numbers and hidden conditional text. A table without a tag comes out as a CALS table." },
		{ "application", "packageucf unpackageucf zip archive package epub",
		  "app.packageUCF(folder, file) always puts a file named mimetype first (IDML's type when none is given), and fails with the one word 'packageUCF', "
		  "a broken file left behind, when a name in the folder is not ASCII. For an ordinary zip: Python's zipfile." },
		{ "document xmlelement xmlimportpreference", "importxml reimport update refresh merge mergeimport importstyle again",
		  "importXML over a document that was made from XML writes every element's words again, and what was changed by hand in them goes. In Python, "
		  "indesign.update_xml(doc, file, old=first) puts in only what differs." },
		{ "document xmlelement xmlimportpreference link image", "importxml picture pictures href image images graphic missing",
		  "importXML places the picture of an element's href attribute when it reads file://pictures/a.jpg (beside the XML) or file:///C:/...; "
		  "file:pictures/a.jpg and pictures/a.jpg leave an empty frame without a word. A picture that is not there raises a dialog, and its Cancel stops the "
		  "import: under UserInteractionLevels.NEVER_INTERACT the rest comes in." },
		{ "document textpreference page xmlelement story", "smarttextreflow smarttextreflowsync reflow addpages overflows overset autoflow importxml",
		  "smart text reflow adds its pages some seconds AFTER the script, and until then the story reads as overset. textPreferences.smartTextReflowSync = "
		  "true, set before the text goes in, has them there at the next line." },
	};
	return kAll;
}

/** The words of a text, lower case, at least `least` letters long. */
inline std::vector<std::string> Words(const std::string& text, size_t least)
{
	std::vector<std::string> out;
	std::string word;
	for (size_t i = 0; i <= text.size(); ++i)
	{
		const unsigned char c = (i < text.size()) ? static_cast<unsigned char>(text[i]) : ' ';
		if (c < 0x80 && std::isalnum(c))
			word += static_cast<char>(std::tolower(c));
		else
		{
			if (word.size() >= least)
				out.push_back(word);
			word.clear();
		}
	}
	return out;
}

inline bool Holds(const char* list, const std::vector<std::string>& words, bool byItsStart)
{
	const std::vector<std::string> has = Words(list, 1);
	for (size_t w = 0; w < words.size(); ++w)
		for (size_t h = 0; h < has.size(); ++h)
			if (words[w] == has[h] || (byItsStart && has[h].compare(0, words[w].size(), words[w]) == 0))
				return true;
	return false;
}

/** find="traps": the whole shelf. */
inline bool AsksForAll(const std::string& find)
{
	const std::vector<std::string> words = Words(find, 1);
	return words.size() == 1 && (words[0] == "traps" || words[0] == "trap" || words[0] == "pitfalls");
}

inline std::string Everything()
{
	std::string out = "WHERE INDESIGN'S SCRIPTING DOES SOMETHING ELSE THAN ITS NAME OR HELP SAYS - each measured, with the way round it. dom object=... or "
					  "find=... adds the ones that belong to what it is asked:\n";
	for (size_t i = 0; i < All().size(); ++i)
		out += std::string("  - ") + All()[i].fText + "\n";
	return out;
}

/** The lines that belong to a question of dom; "" for none.
	@param object IN the object asked about, or "".
	@param find IN the words asked for, or "". */
inline std::string For(const std::string& object, const std::string& find)
{
	const size_t kMost = 3;
	std::vector<std::string> objects = Words(object, 1);
	for (size_t i = 0, n = objects.size(); i < n; ++i)			// the collection's name says the object's
		if (objects[i].size() > 3 && objects[i][objects[i].size() - 1] == 's')
			objects.push_back(objects[i].substr(0, objects[i].size() - 1));
	const std::vector<std::string> words = Words(find, 4);
	std::string out;
	size_t shown = 0, more = 0;
	for (size_t i = 0; i < All().size(); ++i)
	{
		const Trap& t = All()[i];
		const bool ofObject = Holds(t.fObjects, objects, false);
		const bool ofWords = Holds(t.fWords, words, true);
		if (words.empty() ? !ofObject : !(ofWords && (objects.empty() || ofObject)))
			continue;
		if (shown == kMost)
		{
			++more;
			continue;
		}
		++shown;
		out += std::string(out.empty() ? "\nMEASURED - what its name and help do not say:\n" : "") + "  - " + t.fText + "\n";
	}
	if (more > 0)
		out += "  (" + std::to_string(more) + " more: find=\"traps\" lists them all)\n";
	return out;
}

}	// namespace KESDomTraps

#endif // __KESDomTraps_h__
