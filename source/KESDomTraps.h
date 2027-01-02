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

#include <algorithm>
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
		  "in ExtendScript some properties drop a NAME without an error (run_python takes it, and refuses one there is none of): item.appliedObjectStyle = 'Picture' "
		  "changes nothing - give the object; appliedConditions = ['Draft'] takes all conditions off; bulletsCharacterStyle, numberingCharacterStyle, "
		  "footnoteMarkerStyle and hyperlinkTextSource.appliedCharacterStyle read [None]; kinsokuSet and mojikumi read NOTHING - KinsokuSet.HARD_KINSOKU, and in "
		  "a document an English InDesign made not before doc.kinsokuTables.add({name: 'x'}).remove() and the same of mojikumiTables." },
		{ "pageitem rectangle textframe oval polygon graphicline group page viewpreference", "geometricbounds visiblebounds bounds rulerorigin origin right-hand page corner position",
		  "geometricBounds counts from where the document's ruler origin says - the spread's left edge until viewPreferences.rulerOrigin is set - and page.bounds "
		  "from the spread's, so on a right-hand page neither is the place on the page: item.kesPageBounds() reads it from the page's own top left corner, "
		  "item.kesSetPageBounds([top, left, bottom, right]) puts it there." },
		{ "pageitem rectangle textframe oval polygon graphicline group", "horizontallayoutconstraints verticallayoutconstraints dimensionsconstraints liquid layout object-based crash",
		  "horizontalLayoutConstraints and verticalLayoutConstraints take THREE DimensionsConstraints each - the margin before the item, the item, the margin "
		  "after it: an empty list ends InDesign 21, and of a list of two the third is read as no value (run_python refuses both)." },
		{ "textwrappreference pageitem rectangle textframe oval polygon group", "textwrapoffset textwrapmode wrap runaround standoff",
		  "textWrapPreferences.textWrapOffset wants [top, left, bottom, right] round a box (BOUNDING_BOX_TEXT_WRAP, JUMP_OBJECT_TEXT_WRAP) and one length "
		  "round a shape (CONTOUR) - the picture's own where the frame holds one: frame.graphics[0].textWrapPreferences (the frame's reads NOTHING then "
		  "and drops it); set while textWrapMode is NONE it is dropped without an error - the mode first." },
		{ "clippingpathsettings image graphic rectangle psd eps", "clippingtype photoshop_path appliedpathname photoshoppathnames clipping path cutout 30477 invalid parameter",
		  "clippingPath.clippingType = ClippingPathType.PHOTOSHOP_PATH can be refused (Invalid parameter, 30477) though photoshopPathNames has a path: "
		  "clippingPath.appliedPathName = the name of one of them sets the type with it." },
		{ "radiobutton checkbox formfield group", "radiobuttons name choice group grouped form pdf option several chosen at once",
		  "Radio buttons are one choice in the PDF when they have ONE AND THE SAME name (radioButton.name), not by being grouped on the page: "
		  "with a name each, every one is a choice of its own and all can be chosen at once. indesign.pdf_links(file) says so of a finished PDF. The PDF "
		  "keeps ONE description for the whole choice - the first button's (radioButton.description) read at every one: word it for all of them." },
		{ "checkbox radiobutton state", "states fillcolor strokecolor appearance restyle colour color mark square tick dot 11282",
		  "How a check box or a radio button looks is in its states: each (Normal Off, Normal On) holds one group, state.pageItems[0] - its last item is the square, "
		  "with no fill and no stroke, and in Normal On its first is the mark (a Polygon; an Oval in a radio button), Black. Colour those; the button's own "
		  "fillColor cannot be read (11282)." },
		{ "article articlemember pdfexportpreference interactivepdfexportpreference", "articleexportstatus reading order tagged pdf tags accessibility accessible screen reader order ignored includestructure",
		  "The Articles panel's order is the reading order of a tagged PDF only with document.taggedPDFPreferences.structureOrder = "
		  "TaggedPDFStructureOrderOptions.USE_ARTICLES (the panel's 'Use for tagging order in tagged PDF'); else the order the items were made in is. "
		  "indesign.show(file) of the PDF says what is read aloud, in its order." },
		{ "paragraphstyle epubexportpreference", "splitdocument breakdocument epub chapter chapters split one file",
		  "paragraphStyle.splitDocument alone leaves an EPUB one file: epubExportPreferences.breakDocument = True with paragraphStyleName = the name "
		  "of the headings' style makes a file, and so a chapter, of each." },
		{ "text paragraph story textstylerange footnote", "appliedparagraphstyle applyparagraphstyle overrides superscript italic lost footnote number",
		  "text.appliedParagraphStyle = style takes off every setting of the text itself - bold and italic words, the superscript of a footnote's number, "
		  "which then stands full size on the line. text.applyParagraphStyle(style, False) keeps them (True, and clearOverrides(), take them off too)." },
		{ "document tocstyle tocstyleentry tocstyleentries", "createtoc separator contents page number entry tab",
		  "A TOCStyleEntry a script adds has separator \"\" (the dialog's has a tab): the page numbers stand against the words, \"Lines12\" - "
		  "entry.separator = \"^t\", and a right tab in its formatStyle." },
		{ "document tocstyle tocstyleentry", "createtoc placepoint contents",
		  "createTOC's placePoint is [x, y] - across first, unlike geometricBounds - in the ruler's units, on the spread of the window in front, so show "
		  "the page first: app.activeWindow.activePage = page (InDesign ends when no document has a window and the contents does not fit: document.windows.add()). "
		  "x counts from the LEFT EDGE OF THE SPREAD whatever the ruler's origin: add a page's width for its right-hand page. A point off the paper leaves "
		  "the story in no frame. Where the page has a frame of its own already, the contents stands in a second one over it. Made again it is horizontal, "
		  "also when it was vertical: story.kesVertical = True after it. "
		  "A contents of a whole book needs the book handed to it, createTOC(style, replacing, book, placePoint): includeBookDocuments alone gives an empty one." },
		{ "text paragraph paragraphstyle story", "widow orphan widows orphans copyfit copyfitting tracking keepfirstlines keeplastlines keeplinestogether keepwithnext alone lone",
		  "A line alone at the foot or the head of a page: paragraphStyle.keepLinesTogether = True with keepFirstLines = 2 and keepLastLines = 2 - those pages "
		  "end a line short - or, in run_python, indesign.mend_lone_lines(story), which tracks a paragraph by a hair instead and keeps the pages full." },
		{ "textimportpreference textframe insertionpoint story text page", "place txt encoding characterset utf8 mojibake textimport",
		  "place() reads a .txt in app.textImportPreferences.characterSet - ANSI unless somebody chose another - and sets a UTF-8 file in the wrong letters without a "
		  "word: TextImportCharacterSet.UTF8 first (run_python sees to it). The text comes in [Basic Paragraph], whatever style the empty frame had." },
		{ "findgreppreference findtextpreference changegreppreference text document story", "quote quotes quotation straight typographer apostrophe grep",
		  "In Find/Change a straight quote finds every quote of its kind: \" finds the curly ones and the guillemets too, ' the apostrophe. The straight one alone "
		  "is ~\" and ~' in GREP, ^\" and ^' in text." },
		{ "book bookcontent", "bookcontents chapter chapters",
		  "bookContents.add(file, at) puts the chapter AFTER the chapter of that index: 0 is second place; left out or -1 is the end. To have it "
		  "first, add it, then bookContents[i].move(LocationOptions.AT_BEGINNING)." },
		{ "book section", "repaginationoption repaginate insertblankpage automaticpagination odd even folio page number numbering pagenumberstart continuenumbering",
		  "A chapter started on the next odd or even page (RepaginateOption.NEXT_ODD_PAGE) with book.insertBlankPage = False is NAMED 21 - the Pages panel, a "
		  "contents, an index and a cross-reference say so - and its automatic page numbers PRINT 20, on the screen and in a PDF: insertBlankPage = True, or "
		  "that chapter's section.continueNumbering = False with pageNumberStart = 21. book.kesCheckReferences() finds it. A chapter added while "
		  "automaticPagination is on is renumbered there and then, with an alert when its text no longer fits: set the options first." },
		{ "book bookcontent", "repaginate updateallnumbers automaticpagination repaginationoption activebook page number numbering restart move",
		  "With several books open InDesign numbers by the one in front: repaginate(), updateAllNumbers(), automaticPagination, repaginationOption and a "
		  "chapter's move(), asked in ExtendScript of a book that is not app.activeBook, begin its chapters at page 1 again and save them so - "
		  "app.activeBook = book first. run_python does it by itself." },
		{ "interactivepdfexportpreference", "exportfile interactive pdf pagerange settings buttons viewpdf",
		  "One interactive PDF with settings of its own, everything put back after it: document.kesExportPDF(file, {'exportReaderSpreads': False, 'rasterResolution': 200}, "
		  "kesInteractive=True) - kesWithLayers, kesWithoutLayers and kesConditionSet turn layers and conditions for that file alone, the document as it was. "
		  "exportFile leaves what was set in app.interactivePDFExportPreferences there." },
		{ "document book pdfexportpreference pdfexportpreset", "exportfile pdf preset pagerange settings",
		  "exportFile with a PDF preset still takes pageRange, viewPDF and useSecurity from app.pdfExportPreferences - a range an export before it "
		  "left there writes those pages alone - and leaves the preset's values in them. kesExportPDF(file, {pageRange: \"1-3\"}, preset) takes the "
		  "settings of one export and puts everything back." },
		{ "application font", "fonts itembyname isvalid status missing installed",
		  "app.fonts.itemByName(name).isValid is True for a font that is not there: ask .status == FontStatus.INSTALLED." },
		{ "paragraph paragraphstyle text story", "bulletsandnumberingresulttext numberingresultnumber number numbered numbering list",
		  "bulletsAndNumberingResultText reads \"\" and numberingResultNumber -1 until the text is composed (story.recompose() first; run_python sees to it), "
		  "and of overset text always." },
		{ "paragraphstyle crossreferenceformat buildingblock crossreferencesource paragraph", "numberingexpression paragraph_number separator space tab caption figure",
		  "A cross-reference's paragraph number leaves off the tab, the em space or the \". \" its numbering ends with, but keeps a full-width space (U+3000) and "
		  "sets a gap after the number: end numberingExpression with ^m (an em space) or ^t." },
		{ "cell table row column", "overflows overset overflow",
		  "cell.overflows read right after an edit of the same script can be the answer from before it: document.recompose() first." },
		{ "textframepreference textframe objectstyle", "column rule columnrule line between columns columnruleoffset columnrulestrokewidth",
		  "The line between a frame's columns needs columnRuleOverride = True first; its columnRuleOffset, columnRuleTopInset, columnRuleBottomInset and "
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
		{ "text character paragraph characterstyle paragraphstyle", "shatai shataimagnification shataidegreeangle slant",
		  "shataiMagnification and shataiDegreeAngle count in hundredths: 3000 is 30%, 4500 is 45 degrees." },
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
		  "mathObject it returns. It is given the page, the layer and the point too, and stands in a rectangle of its own. "
		  "An RGB or HSB colour as appliedMathMLSwatch, the object or its name, ends InDesign 21 (run_python refuses it): appliedMathMLRgbColor = [red, green, blue], "
		  "0 to 255, or a CMYK swatch." },
		{ "page spread document pageitem link", "contentplace placepoint linkpageitems linked copy missing",
		  "contentPlace reads its placePoint on the spread of the item it copies: onto another spread the copy can land off by the distance between the "
		  "two, off the page even. Read its geometricBounds, and move it where they are not what was asked: copy.move(to=[x, y]). placeAndLink, for a story, and place are right. "
		  "A linked copy's link is to the FILE of the document it was made from: save that document after contentPlace, before closing it - closed without, the link is missing." },
		{ "tablestyle", "tablestyles headerregionsameasbodyregion footerregionsameasbodyregion leftcolumnregionsameasbodyregion rightcolumnregionsameasbodyregion regioncellstyle",
		  "a table style's ...RegionSameAsBodyRegion is refused whatever it is set to (InDesign error 46600): give the region its cell style alone - "
		  "headerRegionCellStyle, footerRegionCellStyle, leftColumnRegionCellStyle, rightColumnRegionCellStyle - and it stands apart from the body's." },
		{ "table cell row column textframe insertionpoint", "tables make rows fill filled contents everyitem pointsize justification inset at once",
		  "a table is filled at once: table.contents = [every cell's text, row after row] (as many as it has cells). Its look too: "
		  "table.cells.everyItem().texts.everyItem().pointSize = 10; table.columns[1].cells.everyItem().texts.everyItem().justification = ...; "
		  "table.cells.everyItem().topInset = 4. In Python everyItem().texts[0] is the first cell's alone; in ExtendScript it is each one's." },
		{ "link", "links outofdate modified status update",
		  "link.status follows a change of the file on disk by itself, but only after some 10 seconds." },
		{ "document xmlelement dtd xmlimportpreference", "validate validation dtds importdtd importxml doctype valid removeunmatchedexisting",
		  "xmlElement.validate() with no DTD in the document answers an empty list, as for a valid one: read document.dtds.count() first. importXML(file) "
		  "brings in the DTD its DOCTYPE names - and with xmlImportPreferences.removeUnmatchedExisting = True an XML without a DOCTYPE takes out the DTD "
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
		  "a style sheet runs as XML comes in - XSLT 3.0 too - with xmlImportPreferences.allowTransform = True, .transformFilename = File(...), then "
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
		{ "xmlelement pageitem rectangle textframe polygon oval insertionpoint", "markup placexml placeintoinlineframe anchored inline picture tag",
		  "!! element.markup(item) ENDS InDesign when the item is anchored in the text of that element, or of one inside it (run_python refuses it): anchor it in the "
		  "parent's text, before or after the element, and then element.markup(item) - the anchor goes to the element's place. element.placeIntoInlineFrame([width, height]) "
		  "makes the frame and tags it in one step; a picture its href does not reach raises a dialog there." },
		{ "document datamerge datamergepreference datamergeoption", "mergerecords rowspacing columnspacing arrangeby recordsperpage multiple trial exportfile labels",
		  "a data merge makes no document inside a trial, a read or an undo step, and raises no error; in Python indesign.merge_records(doc, trial=True) makes one, reads "
		  "it and closes it. rowSpacing and columnSpacing count from the box round ALL the design's items, not from the page: items 51 mm high with a rowSpacing of 3 mm "
		  "repeat every 54. Labels (label, insertLabel) are copied to every card. A second merge knows nothing of the first: what was changed by hand is in the old document alone." },
		{ "document book storywindow", "packageforprint package includepdf pdf story editor crash ends",
		  "!! packageForPrint with includePdf = True ENDS InDesign 21 while a Story Editor window is in front (run_python refuses it): app.activeWindow = "
		  "doc.layoutWindows[0] first, or a package without the PDF and doc.exportFile for that." },
		{ "document language languagewithvendors userdictionary hyphenationexception spellpreference story", "spell spelling misspelled dictionary addedwords addexception hyphenationexceptions "
		  "kesspellingerrors dynamicspellcheck unchecked house name",
		  "a word the DOCUMENT is to know - a name its house uses - goes into one of doc.hyphenationExceptions, by language: InDesign's own check takes it "
		  "as right, and it goes with the file (app.userDictionaries are this PC's). ExtendScript's itemByName('English: UK') gives the NEXT language there, and none for "
		  "the others: loop for the one whose .name it is (run_python finds the right one), then .addException(['Aldham']); .addedExceptions reads them back. story.kesSpellingErrors is "
		  "what Dynamic Spelling has checked: all UNCHECKED while app.spellPreferences.dynamicSpellCheck is off (turning it on marks the open documents as "
		  "changed, though nothing in them is) - language.kesIsWordCorrect(word) asks the dictionary itself of one word, and so does this server's tool proof of a whole document." },
		{ "link document story linkedstoryoption linkedpageitemoption contentplacerobject", "packageforprint package linked story linked box link_missing missing links copy source unsaved instructions.txt",
		  "a link to a story or an item of ANOTHER document (house.indd#About us) is kept by what that document's FILE holds: linked while the document is open and "
		  "not saved since, it reads LinkStatus.LINK_MISSING in a packaged copy, though packageForPrint answers True and its Instructions.txt says 0 Missing. "
		  "Save the source document first, then package - and to be sure open the packaged copy and read its links' status." },
		{ "change story document wordrtfimportpreference", "place docx word track changes preservetrackchanges username author reviewer changes",
		  "Word's tracked changes come over with their dates and WITHOUT the names of who made them: change.userName reads \"\" (read-only). The names "
		  "stand in the .docx itself, w:author of each w:ins and w:del in word/document.xml - zipfile reads it in run_python - beside each one's date and words. "
		  "To have them here: the story exported to ICML, UserName=\"$ID/\" of each Change written over with the name there, the ICML placed in its stead and unlinked." },
		{ "change story text cell footnote", "reject rejected rejecting undo track changes redline deletion insertion words lost gone accept everyitem order",
		  "!! change.reject() in the wrong order LOSES WORDS: where a deletion and an insertion stand at one place (\"1987\" struck out, \"1978\" typed), rejecting the "
		  "insertion first takes the struck-out words away for good. From the first on - while (story.changes.length) story.changes[0].reject() - each comes back; "
		  "from the last on, or the insertions first, they do not. change.accept() of what is to stay, the same way." },
		{ "document link story linkedstoryoption section", "createalternatelayout alternate layout linktextstories createtextstyles linked story update out of date screen landscape",
		  "createAlternateLayout makes more than pages: a style group named after the layout (its copies use the styles in it), a parent page of its own, and with "
		  "linkTextStories every story linked to the one it was copied from, the parent's too. !! link.update() writes that copy's whole text ANEW: words changed in it by hand, "
		  "formatting by hand and the widths of a table's columns go - set those in the layout's own styles, and try the update with trial=true first." },
		{ "nestedlinestyle nestedlinestyles paragraphstyle", "repeatlast linecount repeat alternating every other line 30615 not applicable",
		  "a repeat is an entry of its own in nestedLineStyles, after the ones it repeats: add({appliedCharacterStyle: a, lineCount: 1}), the same with b, then "
		  "add({repeatLast: 2}) - a, b, a, b to the end. Given beside a style and its lineCount it takes their place; 0 is refused (30615, \"not applicable\") - no "
		  "repeat is no repeatLast at all, which reads -1." },
		{ "document book", "packageforprint package ignorepreflighterrors false nothing packaged preflight rgb",
		  "packageForPrint answers False and makes nothing, without a word, where ignorePreflightErrors is False and one placed picture is RGB or Lab, or a link is "
		  "missing or out of date: True packages all the same (check the links yourself first)." },
		{ "document textframe story text insertionpoint", "place docx word doc rtf several times close crash ends",
		  "!! InDesign 21 often ENDS when the last open document is closed by the same script that has placed Word files in it two times or more (run_python "
		  "refuses it): save there, close it in the next run." },
		{ "document application", "close saveoptions save yes readonly unsaved lost",
		  "document.close(SaveOptions.YES) closes the document also when its file cannot be written (read-only, held by another program), and what was not saved is "
		  "gone: document.save(), which leaves it open on an error, and then close(SaveOptions.NO)." },
		{ "document pageitem rectangle textframe oval polygon group page spread story", "insertlabel extractlabel label labels cut long",
		  "a label holds 65,535 characters once the document is saved: a longer one is read back whole until then, and cut, without a word, when the file is opened "
		  "again. Longer than that: several keys." },
		{ "document textpreference page xmlelement story", "smarttextreflow smarttextreflowsync reflow addpages overflows overset autoflow importxml",
		  "smart text reflow adds its pages some seconds AFTER the script, and until then the story reads as overset. textPreferences.smartTextReflowSync = "
		  "True, set before the text goes in, has them there at the next line. A script that adds pages for the text itself sets smartTextReflow = False "
		  "first (indesign.flow does): InDesign's own come between its requests, and the story runs on in pages 1, 2, 5, 3, 4." },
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

/** Whether a trap's words answer a question: of one of the alternatives between its "|", two of the words - its only one, where it has one.
	(One common word was enough once: "table width|auto fit" brought the lines on a book's automatic page numbers.) */
inline bool Answers(const Trap& trap, const std::string& find)
{
	size_t from = 0;
	while (from <= find.size())
	{
		const size_t bar = std::min(find.find('|', from), find.size());
		const std::vector<std::string> words = Words(find.substr(from, bar - from), 3);
		size_t held = 0, inWords = 0;
		for (size_t i = 0; i < words.size(); ++i)
		{
			const std::vector<std::string> one(1, words[i]);
			const bool said = Holds(trap.fWords, one, words[i].size() > 3);
			inWords += said ? 1 : 0;
			held += (said || Holds(trap.fObjects, one, false)) ? 1 : 0;
		}
		if (inWords > 0 && held >= std::min<size_t>(2, words.size()))
			return true;
		from = bar + 1;
	}
	return false;
}

/** find="traps": the whole shelf; find="traps xml": those of a subject. (InDesign has trap presets of its own: "trap" with a word beside it is theirs.) */
inline bool AsksForAll(const std::string& find)
{
	const std::vector<std::string> words = Words(find, 1);
	return !words.empty() && (words[0] == "traps" || words[0] == "pitfalls" || (words.size() == 1 && words[0] == "trap"));
}

inline std::string Everything(const std::string& find)
{
	std::vector<std::string> words = Words(find, 2);
	if (!words.empty())
		words.erase(words.begin());
	std::string lines;
	size_t held = 0;
	for (size_t i = 0; i < All().size(); ++i)
	{
		const Trap& t = All()[i];
		if (!words.empty() && !Holds(t.fObjects, words, true) && !Holds(t.fWords, words, true) && !Holds(t.fText, words, true))
			continue;
		++held;
		lines += std::string("  - ") + t.fText + "\n";
	}
	if (held == 0)
		return "No line of the shelf holds those words; find=\"traps\" lists all " + std::to_string(All().size()) + ".\n";
	return "WHERE INDESIGN'S SCRIPTING DOES SOMETHING ELSE THAN ITS NAME OR HELP SAYS - each measured, with the way round it"
		   + (words.empty() ? std::string(". dom object=... or find=... adds the ones that belong to what it is asked; find=\"traps xml\" lists a subject's")
							: " (" + std::to_string(held) + " of " + std::to_string(All().size()) + ")") + ":\n" + lines;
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
		const bool ofWords = Answers(t, find);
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
