//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (KES): the four-character codes its script names have.
//
//  A script engine matches on the four characters, never on the C++ name beside them, so these are allocated centrally in
//  a registry and checked against four places before use: ScriptingDefs.h (Adobe's own),
//  GenericID.h, every Kohaku header, and the registry's RETIRED lines. Skipping the fourth is how a code that was deliberately
//  withdrawn gets handed out again. One name has one code: an argument of an earlier name takes that name's code.
//
//  The scheme is [kind][K][tag][member]; the first tag is 'M' (the later ones are noted where each begins). Kohaku MCP for Adobe
//  InDesign has its own few in a header of its own, and the two both use are in KESDoorID.h. Which plug-in declares a code
//  changes nothing for a script.
//
//========================================================================================

#ifndef __KESScriptingDefs_h__
#define __KESScriptingDefs_h__

#include "KESDoorID.h"		// en_KESPython, p_KESPixelBounds

// Caption Setup's script objects (KESCaptionPrefs.cpp). The COM names their CLSIDs give them are this plug-in's own.
#define kKESCaptionPreferences_CLSID { 0x7b3f2a10, 0x5c1e, 0x4e2b, { 0x9a, 0x41, 0x2d, 0x6f, 0x11, 0x0c, 0x8e, 0x31 } }
DECLARE_GUID(KESCaptionPreferences_CLSID, kKESCaptionPreferences_CLSID);
#define kKESCaptionLine_CLSID { 0x7b3f2a11, 0x5c1e, 0x4e2b, { 0x9a, 0x41, 0x2d, 0x6f, 0x11, 0x0c, 0x8e, 0x31 } }
DECLARE_GUID(KESCaptionLine_CLSID, kKESCaptionLine_CLSID);
#define kKESCaptionLines_CLSID { 0x7b3f2a12, 0x5c1e, 0x4e2b, { 0x9a, 0x41, 0x2d, 0x6f, 0x11, 0x0c, 0x8e, 0x31 } }
DECLARE_GUID(KESCaptionLines_CLSID, kKESCaptionLines_CLSID);

// Object IDs - unique in the whole DOM (an object is looked up by its ScriptID; a method or a property is not).
enum KESScriptClasses
{
	c_KESCaptionPreferences	= 'cKMp',	// c=class  K=Kohaku  M=MCP  p=caption Preferences
	c_KESCaptionLine			= 'cKMl',	// c=class  K=Kohaku  M=MCP  l=caption Line
	c_KESCaptionLines		= 'cKMs'	// c=class  K=Kohaku  M=MCP  s=caption lineS
};

// Enumerator IDs
enum KESScriptEnumerators
{
	// A NAME INDESIGN'S OWN ENUMERATIONS HAVE TAKES INDESIGN'S CODE. An IDML, a snippet or an ICML is read by
	// enumerator NAME ("Default", "None", "Normal", "Unknown", "Wavy"...) looked up across every enumeration, so the same name
	// under another code made InDesign read its own files wrong: a condition (UnderlineIndicatorAppearance="Wavy") was not made,
	// "Default" and "Unknown" were refused - which of the two codes won changing with the plug-ins loaded. One name has one code
	// among this plug-in's own too (circle, other). Checked against the enumerator names of InDesign's scripting type library.
	// THE FIXED WORDS AS ENUMERATIONS: the types of KES's own, where InDesign has none that fits, and their members
	// (KESEnumWords.cpp maps each to its word).
	//  n=enumeration  K=Kohaku  then KES's tag (W the shapes, M the rest)  then the member.
	en_KESShapeName                      = 'nKWS',	// KesShapeName - the type
	en_KESShapeCircle                    = 'nKWc',	//   KesShapeName.CIRCLE
	en_KESShapePolygon                   = 'nKWp',	//   KesShapeName.POLYGON
	en_KESShapeStar                      = 'nKWs',	//   KesShapeName.STAR
	en_KESShapeRose                      = 'nKWr',	//   KesShapeName.ROSE
	en_KESShapeSpirograph                = 'nKWP',	//   KesShapeName.SPIROGRAPH
	en_KESShapeEpitrochoid               = 'nKWe',	//   KesShapeName.EPITROCHOID
	en_KESShapeLissajous                 = 'nKWl',	//   KesShapeName.LISSAJOUS
	en_KESShapeSuperformula              = 'nKWu',	//   KesShapeName.SUPERFORMULA
	en_KESShapeSuperellipse              = 'nKWU',	//   KesShapeName.SUPERELLIPSE
	en_KESShapeHeart                     = 'nKWh',	//   KesShapeName.HEART
	en_KESShapeButterfly                 = 'nKWb',	//   KesShapeName.BUTTERFLY
	en_KESShapeSpiral                    = 'nKWi',	//   KesShapeName.SPIRAL
	en_KESShapeLogSpiral                 = 'nKWL',	//   KesShapeName.LOG_SPIRAL
	en_KESShapeHelix                     = 'nKWx',	//   KesShapeName.HELIX (x=heliX - a curve in space)
	en_KESShapeGoldenSpiral              = 'nKWg',	//   KesShapeName.GOLDEN_SPIRAL
	en_KESShapeGoldenRectangle           = 'nKWG',	//   KesShapeName.GOLDEN_RECTANGLE
	en_KESShapeSunflower                 = 'nKWn',	//   KesShapeName.SUNFLOWER
	en_KESShapeHarmonograph              = 'nKWH',	//   KesShapeName.HARMONOGRAPH
	en_KESShapeMaurer                    = 'nKWm',	//   KesShapeName.MAURER
	en_KESShapeCycloid                   = 'nKWC',	//   KesShapeName.CYCLOID
	en_KESShapeWave                      = 'nKWw',	//   KesShapeName.WAVE
	en_KESShapeZigzag                    = 'nKWz',	//   KesShapeName.ZIGZAG
	en_KESShapeGear                      = 'nKWE',	//   KesShapeName.GEAR
	en_KESShapeFlower                    = 'nKWf',	//   KesShapeName.FLOWER
	en_KESShapeHypocycloid               = 'nKWy',	//   KesShapeName.HYPOCYCLOID
	en_KESShapeEpicycloid                = 'nKWI',	//   KesShapeName.EPICYCLOID
	en_KESShapeLemniscate                = 'nKWM',	//   KesShapeName.LEMNISCATE
	en_KESShapeKnot                      = 'nKWk',	//   KesShapeName.KNOT
	en_KESShapeTeardrop                  = 'nKWt',	//   KesShapeName.TEARDROP
	en_KESShapeBlob                      = 'nKWB',	//   KesShapeName.BLOB
	en_KESShapeRings                     = 'nKWR',	//   KesShapeName.RINGS
	en_KESShapeGuilloche                 = 'nKWo',	//   KesShapeName.GUILLOCHE
	en_KESShapeKoch                      = 'nKWK',	//   KesShapeName.KOCH
	en_KESShapeSnowflake                 = 'nKWN',	//   KesShapeName.SNOWFLAKE
	en_KESShapeDragon                    = 'nKWd',	//   KesShapeName.DRAGON
	en_KESShapeHilbert                   = 'nKWT',	//   KesShapeName.HILBERT
	en_KESShapeSierpinski                = 'nKWa',	//   KesShapeName.SIERPINSKI
	en_KESShapeGosper                    = 'nKWO',	//   KesShapeName.GOSPER
	en_KESShapeTree                      = 'nKWj',	//   KesShapeName.TREE
	en_KESShapeFern                      = 'nKWF',	//   KesShapeName.FERN
	en_KESShapeCassini                   = 'nKWA',	//   KesShapeName.CASSINI
	en_KESShapeMetaballs                 = 'nKWq',	//   KesShapeName.METABALLS
	en_KESShapeContours                  = 'nKWv',	//   KesShapeName.CONTOURS
	en_KESItemPart                       = 'nKMI',	// KesItemPart - the type
	en_KESItemPartAny                    = 'nKMa',	//   KesItemPart.ANY
	en_KESItemPartFill                   = 'Fill',	//   KesItemPart.FILL
	en_KESItemPartStroke                 = 'Strk',	//   KesItemPart.STROKE
	en_KESTightness                      = 'nKMT',	// KesTightness - the type
	en_KESTightnessVeryLoose             = 'nKMv',	//   KesTightness.VERY_LOOSE
	en_KESTightnessLoose                 = 'nKMl',	//   KesTightness.LOOSE
	en_KESTightnessNormal                = 'norm',	//   KesTightness.NORMAL
	en_KESTightnessTight                 = 'nKMt',	//   KesTightness.TIGHT
	en_KESTightnessVeryTight             = 'nKMV',	//   KesTightness.VERY_TIGHT
	en_KESTightnessUnknown               = 'Unkn',	//   KesTightness.UNKNOWN
	en_KESDestinationState               = 'nKMD',	// KesDestinationState - the type
	en_KESDestinationStateOk             = 'nKMo',	//   KesDestinationState.OK
	en_KESDestinationStateMissing        = 'nKMm',	//   KesDestinationState.MISSING
	en_KESDestinationStateHiddenLayer    = 'nKMh',	//   KesDestinationState.HIDDEN_LAYER
	en_KESDestinationStateHiddenCondition = 'nKMH',	//   KesDestinationState.HIDDEN_CONDITION
	en_KESDestinationStateHiddenItem     = 'nKMi',	//   KesDestinationState.HIDDEN_ITEM
	en_KESDestinationStateMasterPage     = 'nKMA',	//   KesDestinationState.MASTER_PAGE
	en_KESDestinationStatePasteboard     = 'nKMp',	//   KesDestinationState.PASTEBOARD
	en_KESDestinationStateOverset        = 'nKMO',	//   KesDestinationState.OVERSET
	en_KESDestinationStateDeleted        = 'nKMd',	//   KesDestinationState.DELETED
	en_KESDestinationStateNote           = 'nKMN',	//   KesDestinationState.NOTE
	en_KESDestinationStateOtherLocation  = 'nKMe',	//   KesDestinationState.OTHER_LOCATION
	en_KESDestinationStateUnknown        = 'Unkn',	//   KesDestinationState.UNKNOWN
	en_KESPlugInState                    = 'nKMP',	// KesPlugInState - the type
	en_KESPlugInStateLoaded              = 'nKML',	//   KesPlugInState.LOADED
	en_KESPlugInStateNotForThisProduct   = 'nKMF',	//   KesPlugInState.NOT_FOR_THIS_PRODUCT
	en_KESPlugInStateNotForThisFeatureSet = 'nKMr',	//   KesPlugInState.NOT_FOR_THIS_FEATURE_SET
	en_KESPlugInStateFailed              = 'nKME',	//   KesPlugInState.FAILED
	en_KESPlugInStateNotLoaded           = 'nKMg',	//   KesPlugInState.NOT_LOADED
	en_KESPlugInImportance               = 'nKMU',	// KesPlugInImportance - the type
	en_KESPlugInImportanceCritical       = 'nKMR',	//   KesPlugInImportance.CRITICAL
	en_KESPlugInImportanceDefault        = 'Dflt',	//   KesPlugInImportance.DEFAULT_VALUE - the DOM's word for a member named default
	en_KESPlugInImportanceIgnore         = 'nKMG',	//   KesPlugInImportance.IGNORE
	en_KESSpellingErrorKind              = 'nKMK',	// KesSpellingErrorKind - the type
	en_KESSpellingErrorKindMisspelled    = 'nKMk',	//   KesSpellingErrorKind.MISSPELLED
	en_KESSpellingErrorKindRepeated      = 'nKMq',	//   KesSpellingErrorKind.REPEATED
	en_KESSpellingErrorKindUncapitalized = 'nKMz',	//   KesSpellingErrorKind.UNCAPITALIZED
	en_KESSpellingErrorKindUncapitalizedSentence = 'nKMZ',	//   KesSpellingErrorKind.UNCAPITALIZED_SENTENCE
	en_KESSpellingErrorKindUnchecked     = 'nKMx',	//   KesSpellingErrorKind.UNCHECKED
	en_KESEpubPageBreakSource            = 'nKMJ',	// KesEpubPageBreakSource - the type
	en_KESEpubPageBreakSourceNone        = 'none',	//   KesEpubPageBreakSource.NONE
	en_KESEpubPageBreakSourceIsbn        = 'nKMX',	//   KesEpubPageBreakSource.ISBN
	en_KESEpubPageBreakSourceOther       = 'nKMY',	//   KesEpubPageBreakSource.OTHER
	// The plug-in list (KESPlugInManager): what a plug-in is, read from its file. The tag F's enumerators.
	en_KESPlugInKind                     = 'nKFK',	// KesPlugInKind - the type
	en_KESPlugInKindRequired             = 'nKFr',	//   KesPlugInKind.REQUIRED - InDesign's own, .rpln
	en_KESPlugInKindAdobe                = 'nKFa',	//   KesPlugInKind.ADOBE - Adobe's, .apln: InDesign warns at its start when one is left out
	en_KESPlugInKindOther                = 'nKMY',	//   KesPlugInKind.OTHER - a third party's or one's own, .pln
	en_KESPlugInKindThis                 = 'nKFt',	//   KesPlugInKind.THIS - Kohaku Extend Scripting for Adobe InDesign's two
	en_KESKinsoku                        = 'nKDK',	// KesKinsoku - the type (tag D - the letters of nKM? are all taken)
	en_KESKinsokuNone                    = 'none',	//   KesKinsoku.NONE
	en_KESKinsokuPushedIn                = 'nKDi',	//   KesKinsoku.PUSHED_IN
	en_KESKinsokuPushedOut               = 'nKDo',	//   KesKinsoku.PUSHED_OUT
	en_KESKinsokuHanging                 = 'nKDh',	//   KesKinsoku.HANGING
	en_KESKinsokuUnknown                 = 'Unkn',	//   KesKinsoku.UNKNOWN - not judged (the use-it round: an error stopped a whole everyItem)
	// InDesign's own window (KESAppWindow), tag E. kes words for the values: InDesign's own "normal" ('norm') is a
	//  word of many enumerations, and InDesign has no enumerator for a maximized or a minimized window.
	en_KESWindowStateKind                = 'nKEK',	// KesWindowStateKind - the type
	en_KESWindowStateNormal              = 'nKEn',	//   KesWindowStateKind.KES_NORMAL - neither maximized nor minimized
	en_KESWindowStateMaximized           = 'nKEx',	//   KesWindowStateKind.KES_MAXIMIZED
	en_KESWindowStateMinimized           = 'nKEi'	//   KesWindowStateKind.KES_MINIMIZED
};

// The methods, events, properties and arguments: each feature's codes together, in the order the features were made. The C++ name
// says the kind - e_ a method or an event, p_ a property or an argument (an argument is declared in 'p' form too: the AppleEvent
// model's way and Adobe's own, BscME.fr's p_BscMEPara).
enum KESScriptMembers
{
	// The task-start copy. A method, not a property: "take it now" is a verb with an answer (the stamp), not a state to assign.
	e_KESTaskStart	= 'eKMs',	// e=method  K=Kohaku  M=MCP       s=task Start
	// Takes ruby off the text it is called on, all thirty attributes of it (on every text object). KESID.h says why it is published.
	e_KESClearRuby	= 'eKMr',	// e=method  K=Kohaku  M=MCP       r=Ruby (clear it)
	// Caption Setup (KESCaptionPrefs.cpp).
	e_KESAddCaptionLine						= 'eKMa',	// a=Add a caption line
	e_KESRemoveCaptionLine					= 'eKMd',	// d=Delete a caption line
	e_KESGetNumInfoProviders					= 'eKMn',	// n=Number of what a line's metadata can be
	e_KESGetInfoProviderDescriptionString	= 'eKMg',	// g=Get its description
	// A glyph with no character of its own put in, as the Glyphs panel does.
	e_KESInsertGlyph							= 'eKMi',	// i=Insert a glyph
	// assignment.kesAddContent(items) - the Assignments panel's Add to Assignment (KESDomGaps.cpp).
	e_KESAddContent							= 'eKMc',	// c=Content
	e_KESTrial								= 'eKMt',	// t=Trial (run, then throw the step away)
	e_KESAfterTextChange						= 'eKMx',	// x=teXt changed (an event, not a method)
	e_KESKeyDown								= 'eKMh',	// h=a key Held now
	// app.kesPDFPageCount(file) - a PDF's pages, read from the file's own structure (KESPdfRead).
	e_KESPDFPageCount						= 'eKMp',	// p=a PDF's Pages
	// app.kesInflate(file, to[, at][, length]) - a zlib stream standing in a file, inflated into another file.
	e_KESInflate								= 'eKFz',	// z=zlib
	// app.kesPDFPageBoxes(file, page) / kesPDFSourcePages(file) - one page's boxes, and the InDesign pages an exported PDF's
	//  pages were made from (KESPdfRead).
	e_KESPDFPageBoxes						= 'eKFb',	// b=Boxes
	e_KESPDFSourcePages						= 'eKFo',	// o=Origin
	// ON Character, not on Application: they answer about one character.
	p_KESRubyOn		= 'pKMn',	// p=property  K=Kohaku  M=MCP       n=ruby is oN (really, not rubyFlag)
	p_KESRubyBase	= 'pKMp',	// p=property  K=Kohaku  M=MCP       p=ruby Parent text
	// Caption Setup (KESCaptionPrefs.cpp).
	p_KESCaptionPreferences		= 'pKMC',	// C=Caption preferences (on app and on a document)
	p_KESFrameOffset				= 'pKMo',	// o=Offset
	p_KESCaptionParagraphStyleID	= 'pKMs',	// s=paragraph Style
	p_KESCaptionLayerName		= 'pKMl',	// l=Layer name
	p_KESGroupCaptionWithImage	= 'pKMg',	// g=Group with the image
	p_KESCaptionAlignment		= 'pKMA',	// A=Alignment
	p_KESInfoProviderIndex		= 'pKMi',	// i=Index (a method's argument)
	p_KESBeforeString			= 'pKMB',	// B=text Before
	p_KESLinkInfoProviderName	= 'pKMP',	// P=metadata Provider
	p_KESAfterString				= 'pKMe',	// e=text aftEr
	// A font's measures (KESFontMetrics.cpp).
	p_KESFontXHeight				= 'pKMx',	// x=X height
	p_KESFontCapHeight			= 'pKMH',	// H=cap Height
	p_KESFontAscent				= 'pKMU',	// U=Up from the baseline
	p_KESFontDescent				= 'pKMD',	// D=Down from the baseline
	p_KESFontEmBox				= 'pKME',	// E=Em box
	p_KESFontIcfBox				= 'pKMI',	// I=Ideographic character face box
	p_KESFontBoundingBox			= 'pKMX',	// X=bounding boX
	// kesInsertGlyph's argument.
	p_KESGlyphID					= 'pKMG',	// G=Glyph ID
	// Where a table's cell or row stands, on Cell and Row (the DOM has neither).
	p_KESParentPage				= 'pKMj',	// j=the page (p, P and the rest were taken)
	p_KESParentTextFrame			= 'pKMw',	// w=Where it is laid out
	// What the DOM cannot do and the user interface can (KESDomGaps.cpp).
	p_KESQRCodeType				= 'pKMq',	// q=QR code's kind
	p_KESQRCodeContents			= 'pKMQ',	// Q=QR code's contents
	p_KESQRCodeColor				= 'pKMk',	// k=its inK
	p_KESFrontBook				= 'pKMF',	// F=the book in Front
	p_KESSelectedBookContents	= 'pKMS',	// S=Selected chapters
	p_KESPlacement				= 'pKML',	// L=Location of a panel
	p_KESIconic					= 'pKMN',	// N=iNto icons
	p_KESClosed					= 'pKMZ',	// Z=shut by its close box
	p_KESContentItems			= 'pKMT',	// T=the Things kesAddContent puts in (its argument)
	p_KESQRCodes					= 'pKMR',	// R=every qR code of a document, as its frame
	// RETIRED, not to be used again: 'pKMJ' - kesTrial takes p_KESJob, not a second code under one name.
	p_KESLastChange				= 'pKMW',	// W=What changed last in a story (kesAfterTextChange's value)
	p_KESPointer					= 'pKMO',	// O=where the pOinter is now
	p_KESKeyName					= 'pKMv',	// v=which key kesKeyDown is asked of
	// A table of contents and the style it was made from, both ways (KESDomGaps.cpp).
	p_KESAppliedTOCStyle			= 'pKMV',	// V=the TOC style a story was made from (V, the last capital free)
	p_KESTOCStories				= 'pKMM',	// M=the stories Made from a TOC style
	p_KESPDFFile					= 'pKM0',	// 0=the file kesPDFPageCount counts (its argument; the letters are all taken)
	p_KESInflateAt				= 'pKFg',	// g=beGins - kesInflate's third argument: the byte of the file the stream begins at
	p_KESInflateLength			= 'pKFh',	// h=How many - its fourth: how many bytes of the file may belong to the stream
	p_KESPDFPageNumber			= 'pKFm',	// m=which page nuMber - kesPDFPageBoxes's second argument, counting from 1
	// Where a layout window's view is looking, read and written.
	p_KESViewCenter				= 'pKM1',	// 1=the view's centre, [x, y] pasteboard points
	p_KESViewOrigin				= 'pKM2',	// 2=the view's top-left, [x, y] pasteboard points
	// A date text variable's Japanese era calendar (the Edit Text Variable dialog's check box).
	p_KESEmperorDate				= 'pKM3',	// 3=the Japanese era calendar on a date variable
	// The default composer - Preferences > Advanced Type > Default Composer, the root paragraph style's.
	p_KESDefaultComposer			= 'pKM4',	// 4=the default composer of the application or a document
	// The text a PDF comment is attached to.
	p_KESCommentText				= 'pKM5',	// 5=the text of the document a PDFComment is on
	p_KESCommentTarget			= 'pKM6',	// 6=what a PDFComment is on: its text, a page item or a page
	// A footnote's and an endnote's number as InDesign numbers it.
	p_KESNoteNumber				= 'pKM7',	// 7=the number
	p_KESNoteNumberText			= 'pKM8',	// 8=as the reference in the text shows it
	p_KESNoteNumberInNote		= 'pKM9',	// 9=as the note itself shows it

	// THE SECOND TAG, D. Text pinned and followed through edits, and copies of page items or of text kept and put back.
	e_KESPin						= 'eKDp',	// text.kesPin(name)
	e_KESPinned					= 'eKDw',	// app.kesPinned(name) - Where the pin is now
	e_KESUnpin					= 'eKDu',	// app.kesUnpin([name])
	p_KESPins					= 'pKDs',	// app.kesPins - the pins' names
	e_KESKeep					= 'eKDk',	// app.kesKeep(name, what)
	e_KESPutBack					= 'eKDb',	// app.kesPutBack(name[, to][, layer])
	e_KESDropKept				= 'eKDd',	// app.kesDropKept([name])
	p_KESKept					= 'pKDk',	// app.kesKept - the copies' names
	p_KESToolName				= 'pKDn',	// the name argument of the six methods above
	p_KESKeepWhat				= 'pKDw',	// kesKeep's what: page items or text
	p_KESPutTo					= 'pKDt',	// kesPutBack's to: a page or text (an insertion point)
	p_KESPutLayer				= 'pKDl',	// kesPutBack's layer
	// layoutWindow.kesItemAt(point[, locked]) - the page item at a point.
	e_KESItemAt					= 'eKDi',	// i=the Item at
	p_KESItemPoint				= 'pKDa',	// a=At: [x, y] pasteboard points, or [page, x, y] as app.kesPointer gives
	p_KESItemLocked				= 'pKDc',	// c=loCked: a locked item is taken too
	// hyperlink.kesAltText - the Hyperlink dialog's Accessibility > Alt Text.
	p_KESAltText					= 'pKDx',	// x=alt teXt
	// paragraph/character/cell/table/object style.kesShortcut - the style options' Shortcut.
	p_KESShortcut				= 'pKDh',	// h=sHortcut
	// document.kesStyleForShortcut(shortcut) - the style a key applies now: two styles can hold one shortcut, and only the newer
	// applies.
	e_KESStyleForShortcut		= 'eKDf',	// f=style For a shortcut
	p_KESShortcutKeys			= 'pKDy',	// y=the keYs
	// The Keyboard Shortcuts dialog's work as the DOM (KESShortcutsDom.cpp): the DOM has applyShortcutSet and nothing else.
	p_KESActionShortcuts			= 'pKDS',	// S=a menu action's Shortcuts (Current Shortcuts)
	e_KESAddShortcut				= 'eKDa',	// a=Add a shortcut (Assign)
	e_KESRemoveShortcut			= 'eKDr',	// r=Remove a shortcut
	p_KESShortcutContext			= 'pKDC',	// C=the Context a shortcut is in (an argument)
	e_KESActionIDForShortcut		= 'eKDA',	// A=the Action a shortcut runs (Currently Assigned to)
	p_KESShortcutContexts		= 'pKDX',	// X=the conteXts there are
	p_KESAllShortcuts			= 'pKDL',	// L=the List of every shortcut (Show Set)
	p_KESShortcutSets			= 'pKDE',	// E=the sEts
	e_KESNewShortcutSet			= 'eKDn',	// n=New Set
	e_KESDeleteShortcutSet		= 'eKDx',	// x=Delete Set (eXpunge)
	p_KESShortcutSetName			= 'pKDN',	// N=a set's Name (an argument)
	p_KESShortcutSetBase			= 'pKDB',	// B=the set a new one is Based on (an argument)
	// A layout window split, and a document's layout windows in the order opened (KESLayoutWindowsDom.cpp).
	p_KESSplit					= 'pKDv',	// v=split View
	e_KESLayoutWindow			= 'eKDo',	// o=in the Order opened
	p_KESOpenOrderIndex			= 'pKDi',	// i=the Index in that order (an argument)
	// The characters whose glyph the font lacks - InDesign's pink boxes - of a story (KESMissingGlyphs.cpp).
	p_KESMissingGlyphs			= 'pKDg',	// g=missing Glyphs
	p_KESMissingMarkGlyphs		= 'pKD6',	// 6=the glyphs of ruby, kenten, bullets and paragraph numbers
	p_KESMissingFonts			= 'pKD7',	// 7=the document's missing fonts as Find Font lists them
	// RETIRED, not to be used again (they are in the list registered with Adobe): 'eKDg', 'pKDj', 'pKDq' and 'pKDu' -
	// kesFindMissingGlyphs and its arguments.
	// app.kesShowCommandLog() - the command log's window opened from a script (Kohaku MCP for Adobe InDesign's window, asked for
	// through KESCaller::ShowCommandLog).
	e_KESShowCommandLog			= 'eKDl',	// l=the Log
	// A page item's W and H as the Transform panel shows them - answered for an item anchored in overset text too
	// (KESItemSize.cpp).
	p_KESWidth					= 'pKDW',	// W=Width
	p_KESHeight					= 'pKDH',	// H=Height
	// What the composer said of a line - InDesign's H&J and Keeps Violations highlights' values (KESLineViolations.cpp).
	p_KESHJViolation				= 'pKDJ',	// J=Justification violation, 0..100
	p_KESHyphenationViolation	= 'pKDY',	// Y=hYphenation violation
	p_KESKeepsViolation			= 'pKDK',	// K=Keeps violation
	p_KESTightness				= 'pKDT',	// T=Tightness
	// Every label of an object, the keys insertLabel put there with the Script Label panel's own: extractLabel needs the key and
	// nothing lists them (KESLabels.cpp).
	p_KESLabels					= 'pKDb',	// b=laBels
	// The pages selected in the Pages panel.
	p_KESSelectedPages			= 'pKDP',	// P=Pages selected
	// Whether a line ends in a hyphen - the composer's own above all, which is no character of the text, so Find does not find it
	// (KESLineViolations.cpp).
	p_KESEndsWithHyphen			= 'pKDe',	// e=Ends with a hyphen
	// What kinsoku did to a line and how far its characters stand outside the column (KESLineViolations): nothing in the wax says
	// the first, and the kinsoku highlight colours by position.
	p_KESKinsoku					= 'pKWk',	// k=Kinsoku (tag W: pKDk is taken)
	p_KESAki						= 'pKWj',	// j=Japanese spacing (tag W: a and k taken) - text.kesAki
	p_KESOverhang				= 'pKDo',	// o=Overhang
	// A table cell's box as geometricBounds gives a rectangle's (KESTableWhere::RulerBox).
	p_KESGeometricBounds			= 'pKDG',	// G=Geometric bounds
	// The Transform panel's X and Y: where its reference point is, in the rulers' coordinates (KESItemSize - the panel's own
	// reference point read from the layout window).
	p_KESX						= 'pKD1',	// 1=the first of the two
	p_KESY						= 'pKD2',	// 2=the second
	// A placed image's own pixels (actualPpi x size spoils with a rotation or a shear) and an item's path length (KESItemFacts).
	p_KESPixelWidth				= 'pKD3',	// 3, 4=the image's pixels across and down
	p_KESPixelHeight				= 'pKD4',
	p_KESPathLength				= 'pKD5',	// 5=the path's length
	// RETIRED, not to be used again: 'pKDI', 'eKDI', 'eKDR' and 'pKDF' - a document's internal stories (KESID.h says why).
	// story.kesChangeCounts / document.kesChangeCount - has it been edited since it was last looked at: numbers that only go up,
	// compared with the ones read before.
	p_KESStoryChangeCount		= 'pKDm',	// m=modifications of a story (its text model's three counters)
	p_KESDocumentChangeCount		= 'pKDM',	// M=Modifications of a document (the commands that named it)
	// story.kesTaskStartContents - a copy of the task start's text, never an object of its clone (KESTaskStartDom).
	p_KESTaskStartContents		= 'pKDO',	// O=the Origin's contents (the task start)
	// pageItem.kesContains(point[, part]) / pageItem.kesOverlaps(other) (hit tests and
	// geometry without drawing; KESGeometry). The point is kesItemAt's own parameter, p_KESItemPoint.
	e_KESContains				= 'eKDc',	// c=Contains
	p_KESContainsPart			= 'pKDp',	// p=the Part: "fill", "stroke" or "any"
	e_KESOverlaps				= 'eKDv',	// v=oVerlaps
	p_KESOverlapsOther			= 'pKDz',	// z=the other item
	// where a text's caret stands (KESCaret): the Info panel's X and Y there, and the caret as InDesign draws it
	p_KESCaret					= 'pKDr',	// r=caRet
	p_KESCaretLine				= 'pKDd',	// d=the caret as Drawn
	// the Links panel's selection
	p_KESSelectedLinks			= 'pKDf',	// f=the linked Files selected
	// app.kesSendSelection() - the selection's queued messages sent now, as InDesign does at idle.
	e_KESSendSelection			= 'eKDs',	// s=Send the selection
	// app.kesClipboardText - the clipboard's text, read and set (ExtendScript has no clipboard of its own).
	p_KESClipboardText			= 'pKDV',	// V=what Ctrl+V pastes
	// app.kesDefaultsSize - how many bytes the file InDesign Defaults is (a script cannot measure it itself:
	// InDesign holds the file, and ExtendScript's File.length answers -1).
	p_KESDefaultsSize			= 'pKDZ',	// Z=siZe
	// story / document / text .kesSpellingErrors - the words InDesign's spelling record marks (KESSpelling.cpp).
	p_KESSpellingErrors			= 'pKDU',	// U=the wavy Underline
	// pageItem.kesOverride(page) - a master item overridden where InDesign's own UI puts it (KESMasterOverride.cpp).
	e_KESOverride				= 'eKDO',	// O=Override
	p_KESOverridePage			= 'pKDA',	// A=the page it is Applied onto (an argument)
	// THE THIRD TAG, I.
	e_KESResetWarningDialogs		= 'eKIr',	// r=reset - app.kesResetWarningDialogs() (KESDomGaps)
	p_KESLocked					= 'pKIl',	// l=locked - story.kesLocked (KESStoryLock)
	p_KESOutOfDate				= 'pKIo',	// o=out of date - crossReferenceSource.kesOutOfDate (KESXRefState)
	p_KESDestinationState		= 'pKIt',	// t=desTination - crossReferenceSource.kesDestinationState
	p_KESUpdatedContents			= 'pKIu',	// u=updated - crossReferenceSource.kesUpdatedContents
	p_KESHasTransparency			= 'pKIx',	// x=transparency (XP, InDesign's word) - pdf.kesHasTransparency (KESItemFacts)
	p_KESSpotColors				= 'pKIi',	// i=inks - pdf.kesSpotColors
	e_KESMove					= 'eKIm',	// m=move - row / column .kesMove (KESTableMove)
	e_KESDuplicate				= 'eKId',	// d=duplicate - row / column .kesDuplicate
	p_KESReference				= 'pKIR',	// R=Reference - the row or column they go next to (an argument)
	p_KESPosition				= 'pKIP',	// P=Position - "before" or "after" it (an argument)
	e_KESIsWordCorrect			= 'eKIc',	// c=correct - language.kesIsWordCorrect (KESLanguageWords)
	e_KESSpellingSuggestions		= 'eKIs',	// s=suggestions - language.kesSpellingSuggestions
	e_KESSynonyms				= 'eKIy',	// y=sYnonyms - language.kesSynonyms
	e_KESAntonyms				= 'eKIa',	// a=antonyms - language.kesAntonyms
	p_KESWord					= 'pKIW',	// W=Word - the word asked (an argument)
	e_KESInksAt					= 'eKIk',	// k=inKs - page.kesInksAt(point) (KESInksAt; its point is p_KESItemPoint's)
	// A page's pixels as hashes (KESPixelHash)
	e_KESPixelHash				= 'eKIh',	// h=hash - page.kesPixelHash([bounds], [dpi])
	e_KESPixelHashGrid			= 'eKIg',	// g=grid - page.kesPixelHashGrid([cols], [rows], [dpi])
	p_KESPixelDpi				= 'pKId',	// d=dpi - the resolution it is rendered at (an argument)
	p_KESGridCols				= 'pKIc',	// c=columns - tiles across (an argument)
	p_KESGridRows				= 'pKIr',	// r=rows - tiles down (an argument)
	// How much text a style is applied to (KESStyleUse)
	p_KESUseCount				= 'pKIn',	// n=number - paragraphStyle / characterStyle.kesUseCount
	// An unsaved document's name (document.name is read-only to a script)
	p_KESDocName					= 'pKIN',	// N=Name - document.kesName: an unsaved document's name, its window's title
	// The Info panel's counts, of a document or a story (KESWordCount)
	p_KESWordCount				= 'pKIw',	// w=words - document / story.kesWordCount
	p_KESTextCounts				= 'pKIs',	// s=statistics - document / story.kesTextCounts, the 16 numbers
	// A placed Photoshop file's layer comps (KESLayerComps): Object Layer Options' Layer Comp
	p_KESLayerComps				= 'pKIL',	// L=Layer comps - image.kesLayerComps, [[name, comment], ...]
	p_KESLayerComp				= 'pKIa',	// a=applied - image.kesLayerComp, the comp shown
	// A path offset, and a stroke made an outline: InDesign has neither (KESOffsetPath)
	e_KESOffsetPath				= 'eKIo',	// o=offset - pageItem.kesOffsetPath(offset[, joins][, miterLimit])
	e_KESOutlineStroke			= 'eKIS',	// S=Stroke outlined - pageItem.kesOutlineStroke()
	p_KESOffsetAmount			= 'pKIf',	// f=oFfset - how far, out (+) or in (-) (an argument)
	p_KESOffsetJoins				= 'pKIj',	// j=joins - "miter", "round" or "bevel" (an argument)
	p_KESOffsetMiterLimit		= 'pKIm',	// m=miter limit (an argument)
	// The character styles a paragraph's nested, nested line and GREP styles give its characters (KESRunInStyles)
	p_KESRunInStyles				= 'pKIe',	// e=nEsted - text / story.kesRunInStyles, [[text, [characterStyle, ...]], ...]
	// A character's glyph as composed and the font it is drawn in (KESCharacterGlyph). Not 'pKMG': that code is
	// kesInsertGlyph's argument, named "kes glyph" - one code, one name.
	p_KESCharGlyphID				= 'pKIG',	// G=Glyph - character.kesGlyphID
	p_KESActualFont				= 'pKIA',	// A=Actual font - character.kesActualFont
	p_KESGlyphs					= 'pKID',	// D=Drawn - text / story.kesGlyphs, the glyphs of each character (KESGlyphRuns)
	p_KESGlyphSubstitutions		= 'pKIE',	// E=Explained - text / story.kesGlyphSubstitutions, [[text, kind, glyphs, features, glyphOf], ...]
	e_KESGlyphAccess				= 'eKIG',	// G=Glyph - font.kesGlyphAccess(glyph): the characters and features that reach a glyph
	e_KESGlyphsOf				= 'eKIF',	// F=the Font's own glyphs - font.kesGlyphsOf(characters); its argument is p_KESTypeCharacters ("kes characters": one name, one code)
	// Where a text stands, line by line (KESCaret::LineBoxes). Not "kes bounds": that name is kesPixelHash's
	// argument ('pKIb') - one name, one code.
	p_KESLineBoxes				= 'pKIB',	// B=Boxes - text.kesLineBoxes, [[page, [y1, x1, y2, x2]], ...]
	// Whether what prints uses transparency (KESTransparency): a name of its own - pdf.kesHasTransparency ('pKIx')
	// says what a placed PDF holds, this what the spread, the page or the item uses.
	p_KESUsesTransparency		= 'pKIT',	// T=Transparency - spread / page / pageItem.kesUsesTransparency
	// Where a language's hyphenation breaks a word (KESLanguageWords; its argument is p_KESWord)
	e_KESHyphenate				= 'eKIH',	// H=Hyphenate - language.kesHyphenate(word)
	// What of a text's formatting is its own, by the DOM's names (KESOverrides)
	p_KESOverrides				= 'pKIO',	// O=Overrides - text / story.kesOverrides, [[text, {property: value}], ...]
	e_KESTaskEnd					= 'eKIe',	// e=end - app.kesTaskEnd(): the task start let go, as task_diff action=done
	e_KESTaskChanges				= 'eKIC',	// C=Changes - app.kesTaskChanges(): every value since the task start (KESValuesTool)
	e_KESTaskLooks				= 'eKIL',	// L=Looks - document.kesTaskLooks([pages][, to]) (KESTaskCompareDom)
	e_KESTaskStories				= 'eKIY',	// Y=storY - document.kesTaskStories()
	e_KESTaskCompare				= 'eKIp',	// p=Part - document.kesTaskCompare(items) (KESTaskPart); its argument is p_KESContentItems
	p_KESTaskFrom				= 'pKFV',	// V=an earlier Version - the document kesTaskCompare and kesTaskPutBack take for the task start (an argument)
	e_KESTaskPutBack				= 'eKIb',	// b=Back - document.kesTaskPutBack(items)
	e_KESTaskKeep				= 'eKIK',	// K=Keep - document.kesTaskKeep(items): its argument is p_KESContentItems
	p_KESTaskPages				= 'pKEy',	// y=anY pages named - the ones kesTaskLooks compares; its to is p_KESExportTo
	p_KESMiniSaveInterval		= 'pKIv',	// v=interVal - document / app.kesMiniSaveInterval (KESMiniSave)
	p_KESSpotChannels			= 'pKIp',	// p=plates - image.kesSpotChannels (KESItemFacts)
	p_KESSelectedPathPoints		= 'pKIS',	// S=Selected - app.kesSelectedPathPoints (KESPathPoints)
	p_KESPathPointSelected		= 'pKIk',	// k=picKed - pathPoint.kesSelected (KESPathPoints)
	// What an IDML carries and scripting has no name for: a value by its IDML name (KESIdmlValue; the name argument is
	// p_KESToolName's "kes name") and the page's layout grid (KESLayoutGrid).
	e_KESIdmlValue				= 'eKIV',	// V=Value - app.kesIdmlValue(object, name)
	e_KESSetIdmlValue			= 'eKIW',	// W=Write - app.kesSetIdmlValue(object, name, value)
	p_KESIdmlObject				= 'pKIQ',	// Q=the object Queried - their object argument
	p_KESIdmlValue				= 'pKIV',	// V=Value - kesSetIdmlValue's value argument
	p_KESUseMasterGrid			= 'pKIM',	// M=Master - page.kesUseMasterGrid
	p_KESGridStartingPoint		= 'pKIg',	// g=grid - page.kesGridStartingPoint
	// The command event (KESCommandEvents): a script told when a command it named has run.
	e_KESAfterCommand			= 'eKIA',	// A=After a command - the event kesAfterCommand
	e_KESWatchCommand			= 'eKIw',	// w=watch - app.kesWatchCommand(names)
	e_KESUnwatchCommand			= 'eKIu',	// u=unwatch - app.kesUnwatchCommand(names)
	p_KESCommandNames			= 'pKIz',	// z=the names given - their argument
	p_KESWatchedCommands			= 'pKIY',	// Y=what is watched - app.kesWatchedCommands
	p_KESLastCommand				= 'pKIJ',	// J=Job - document.kesLastCommand, what the event tells
	// The watch and the listener in one call.
	e_KESOnCommand				= 'eKIn',	// n=oN - app.kesOnCommand(names, function)
	p_KESCommandHandler			= 'pKIh',	// h=handler - its function
	// The click events (KESClickEvents), tag E: a person's double click and middle click on the layout.
	e_KESAfterDoubleClick		= 'eKEc',	// c=click - the event kesAfterDoubleClick
	e_KESAfterMiddleClick		= 'eKEm',	// m=middle - the event kesAfterMiddleClick
	p_KESLastClick				= 'pKEw',	// w=where - app.kesLastClick, what the two events tell
	// The document index (KESIndex), tag E.
	e_KESQuery					= 'eKEq',	// q=query - document.kesQuery(sql[, parameters])
	p_KESQuerySql				= 'pKEs',	// s=sql - its statement
	p_KESQueryParameters			= 'pKEp',	// p=parameters - its values for "?"
	e_KESIndexTable				= 'eKEt',	// t=table - document.kesIndexTable(table[, objects][, columns])
	e_KESXPath					= 'eKEx',	// x=xpath - document.kesXPath(expression)
	p_KESXPathExpression			= 'pKEx',	// x=xpath - its expression
	p_KESIndexTableName			= 'pKEn',	// n=name - the table's
	p_KESIndexObjects			= 'pKEo',	// o=objects - its rows, as steps from the document
	p_KESIndexColumns			= 'pKEc',	// c=columns - as paths
	// Where page items stand, asked of many at once (KESSpatial), and the layout windows held still for a function
	// (KESTrial::RunPlain), tag E.
	e_KESOverlappingItems		= 'eKEo',	// o=overlapping - document / pageItem.kesOverlappingItems([by][, stroke][, touch])
	e_KESNearestItems			= 'eKEn',	// n=nearest - pageItem.kesNearestItems([most][, reach])
	e_KESItemsLeaving			= 'eKEl',	// l=leaving - document.kesItemsLeaving([edge][, outsideToo][, stroke])
	e_KESDuplicateItems			= 'eKEd',	// d=duplicates - document.kesDuplicateItems([tolerance])
	e_KESShortBleeds			= 'eKEb',	// b=bleed - document.kesShortBleeds() (KESShortBleed)
	e_KESPageBounds				= 'eKEB',	// B=Bounds - pageItem.kesPageBounds([page]) (KESPagePlace); its page is p_KESOverridePage
	e_KESSetPageBounds			= 'eKES',	// S=Set - pageItem.kesSetPageBounds(bounds[, page]); its bounds are p_KESPixelBounds
	e_KESCheckReferences		= 'eKEC',	// C=Check - book / document.kesCheckReferences() (KESCheckReferences)
	e_KESUpdateReferences		= 'eKEU',	// U=Update - book / document.kesUpdateReferences()
	e_KESWithViewsHeld			= 'eKEh',	// h=held - app.kesWithViewsHeld(job); its argument is p_KESJob
	p_KESJob						= 'pKEj',	// j=job - the function or script text of kesWithViewsHeld and of kesTrial: one name, one code
	p_KESSpatialBy				= 'pKEb',	// b=by - "shape" or "bounds"
	p_KESSpatialStroke			= 'pKEk',	// k=stroKe - its width counts
	p_KESSpatialTouch			= 'pKEt',	// t=touch - an edge in common is enough
	p_KESSpatialMost				= 'pKEm',	// m=most - how many nearest
	p_KESSpatialReach			= 'pKEr',	// r=reach - none farther
	p_KESSpatialEdge				= 'pKEe',	// e=edge - "page", "bleed" or "slug"
	p_KESSpatialOutsideToo		= 'pKEu',	// u=oUtside too
	p_KESSpatialTolerance		= 'pKEl',	// l=toLerance
	// A page, a spread or a page item written to an image file (KESImageExport).
	e_KESExportTIFF				= 'eKIT',	// T=TIFF - page / spread / pageItem.kesExportTIFF(to[, options][, colorSpace][, bounds])
	p_KESExportTo				= 'pKIF',	// F=the File written (its argument)
	p_KESExportOptions			= 'pKIX',	// X=eXport options - a record named as app.pngExportPreferences is (an argument)
	p_KESExportColorSpace		= 'pKIK',	// K=inKs or not - "RGB", "CMYK" or "Gray" (an argument)
	e_KESExportWebP				= 'eKIP',	// P=webP - page / spread / pageItem.kesExportWebP(to[, options][, quality][, lossless][, bounds])
	p_KESExportQuality			= 'pKIq',	// q=quality - 0 to 100 (an argument)
	p_KESExportLossless			= 'pKIZ',	// Z=zero loss - true: every pixel kept (an argument)
	// Tag F: characters and encodings (KESUnicode), what a font says of itself (KESFontMetrics), the plug-ins (KESPlugIns).
	e_KESUnicodeName				= 'eKFu',	// u=unicode - app.kesUnicodeName(character)
	p_KESCharacter				= 'pKFc',	// c=character - its argument: a string, or a code point
	e_KESGuessEncoding			= 'eKFe',	// e=encoding - app.kesGuessEncoding(file) (the argument is p_KESPDFFile's "kes file")
	p_KESFontVendor				= 'pKFv',	// v=vendor - font.kesVendor
	p_KESFontCopyright			= 'pKFr',	// r=rights - font.kesCopyright
	p_KESFontLicenseURL			= 'pKFl',	// l=licence - font.kesLicenseURL
	p_KESFontFromAdobeFonts		= 'pKFa',	// a=Adobe Fonts - font.kesFromAdobeFonts
	p_KESFontHasColorGlyphs		= 'pKFk',	// k=inK of its own (colour) - font.kesHasColorGlyphs
	p_KESFontIsEmoji				= 'pKFj',	// j=emoJi - font.kesIsEmojiFont
	p_KESFontInstallTime			= 'pKFi',	// i=installed - font.kesInstallTime
	// The underline InDesign draws by itself (KESFontMetrics). Capitals: the small letters of tag F are all taken.
	p_KESFontUnderlineOffset		= 'pKFU',	// U=Underline's place - font.kesUnderlineOffset
	p_KESFontUnderlineWeight		= 'pKFW',	// W=its Weight - font.kesUnderlineWeight
	p_KESPlugIns					= 'pKFp',	// p=plug-ins - app.kesPlugIns
	p_KESPlugInsWithData			= 'pKFd',	// d=data - document.kesPlugInsWithData
	// Page items as an SVG file, and a path smoothed (KESSvgExport, KESSmoothPath).
	e_KESExportSVG				= 'eKFs',	// s=SVG - pageItem.kesExportSVG(to[, with][, flatten]) (to is p_KESExportTo's "kes to")
	p_KESSvgWith					= 'pKFw',	// w=with - the other page items written into the same file (an argument)
	p_KESSvgFlatten				= 'pKFf',	// f=flatten - true: the SVG exporter's own flattened output (an argument)
	e_KESSmoothPath				= 'eKFm',	// m=sMooth - pageItem.kesSmoothPath([fidelity][, cornerAngle][, smoothing][, noiseLevel])
	p_KESSmoothFidelity			= 'pKFy',	// y=fidelitY - the point tolerance, in points (an argument)
	p_KESSmoothCorners			= 'pKFn',	// n=corNer - the corner angle threshold, in degrees (an argument)
	p_KESSmoothSmoothing			= 'pKFs',	// s=smoothing (an argument)
	p_KESSmoothNoise				= 'pKFo',	// o=nOise - the noise filter's passes (an argument)
	// The EPUB export's three settings the DOM has no name for (KESEpubPrefs), and an SVG's text as outlines.
	p_KESEpubCoverAltText		= 'pKFt',	// t=alt Text - document.kesEpubCoverAltText
	p_KESEpubPageBreakSource		= 'pKFb',	// b=page Breaks - document.kesEpubPageBreakSource
	p_KESEpubPageBreakSourceText	= 'pKFx',	// x=its teXt - document.kesEpubPageBreakSourceText
	p_KESSvgOutlineText			= 'pKFu',	// u=oUtlines - kesExportSVG's fourth argument: the text as the shapes of its glyphs
	p_KESGraphicFonts			= 'pKFG',	// G=Graphic fonts - document.kesGraphicFonts (KESItemFacts)
	// Every object of a document's database, by class and by the plug-in that owns it (KESPlugIns).
	p_KESObjectCounts			= 'pKFq',	// q=quantities - document.kesObjectCounts
	e_KESListObjects				= 'eKFl',	// l=list - document.kesListObjects([kind][, includeDeleted])
	p_KESListObjectsKind			= 'pKFe',	// e=each of a kind - its first argument: a class or a plug-in
	p_KESListObjectsIncludeDeleted	= 'pKFz',	// z=zapped - its second: the deleted objects still held too
	// The plug-in list (KESPlugInManager).
	p_KESPlugInList				= 'pKFL',	// L=List - app.kesPlugInList
	e_KESPlugInDetails			= 'eKFd',	// d=details - app.kesPlugInDetails(name)
	p_KESPlugInName				= 'pKFN',	// N=Name - kesPlugInDetails' argument
	// RETIRED, not to be used again (registered with Adobe): 'eKFx' kesTurnOffPlugIns, 'eKFi' kesTurnOnPlugIns, 'pKFM' their
	// argument, 'eKFv' kesShowInExplorer, 'eKFk' kesBackUpPlugInConfig.
	// The stamp of a document's own task start, one held per document (KESTaskSource).
	p_KESTaskStartStamp			= 'pKFS',	// S=Stamp - document.kesTaskStartStamp
	// Paths out of arithmetic (KESFormulaPath), tag V (Vector).
	e_KESPlot					= 'eKVp',	// p=plot - pageItem.kesPlot(formula[, scale][, stretch])
	p_KESPlotFormula				= 'pKVf',	// f=formula (an argument)
	p_KESPlotScale				= 'pKVc',	// c=sCale - how long one unit of the formula is (an argument; kesShape's too)
	p_KESPlotStretch				= 'pKVt',	// t=sTretch - the box filled both ways (an argument; kesShape's too)
	p_KESPlotBack				= 'pKWb',	// b=back - a curve in space's far part in another colour: on or off (an argument; kesShape's
												//  too, tag W: 'pKV?' had no letter of it free)
	e_KESShape					= 'eKVs',	// s=shape - pageItem.kesShape(name[, values][, scale][, stretch])
	p_KESShapeName				= 'pKVn',	// n=name (an argument)
	p_KESShapeValues				= 'pKVv',	// v=values (an argument)
	p_KESShapes					= 'pKVl',	// l=the list - app.kesShapes
	e_KESDrawPart				= 'eKVd',	// d=draw - pageItem.kesDrawPart(from, to[, together])
	p_KESPartFrom				= 'pKVr',	// r=fRom (an argument)
	p_KESPartTo					= 'pKVo',	// o=tO (an argument)
	p_KESPartTogether			= 'pKVg',	// g=toGether (an argument)
	e_KESPointsAlong				= 'eKVa',	// a=along - pageItem.kesPointsAlong(count)
	p_KESAlongCount				= 'pKVk',	// k=how many (an argument)
	e_KESShowNow					= 'eKVw',	// w=shoW - app.kesShowNow([milliseconds])
	p_KESShowMilliseconds		= 'pKVm',	// m=milliseconds (an argument)
	e_KESStyleEach				= 'eKVe',	// e=each - text.kesStyleEach(formula) (its argument is p_KESPlotFormula's "kes formula")
	e_KESMorph					= 'eKVm',	// m=morph - pageItem.kesMorph(from, to, amount)
	p_KESMorphFrom				= 'pKVa',	// a=the first shape (an argument)
	p_KESMorphTo					= 'pKVb',	// b=the second shape (an argument)
	p_KESMorphAmount				= 'pKVu',	// u=how far, 0 to 1 (an argument)
	e_KESWorkOut					= 'eKVu',	// u=worked oUt - app.kesWorkOut(formula[, count]) (formula and count are kesPlot's and kesPointsAlong's)
	e_KESRoundPath				= 'eKVr',	// r=round - pageItem.kesRoundPath(radius[, of])
	p_KESRoundRadius				= 'pKVd',	// d=raDius (an argument)
	p_KESRoundOf					= 'pKVs',	// s=the Shape rounded, another item's (an argument; kesWarp's too)
	e_KESWarp					= 'eKVx',	// x=moved across and up - pageItem.kesWarp(formula[, of])
	e_KESColorFrom				= 'eKVc',	// c=colour - text.kesColorFrom(picture[, shades])
	p_KESColorPicture			= 'pKVi',	// i=the pIcture, a page item (an argument)
	p_KESColorShades				= 'pKVh',	// h=sHades of each of red, green and blue (an argument)
	p_KESVertical				= 'pKVy',	// y=down the page, not across - story.kesVertical (KESStoryVertical)
	e_KESTypeEach				= 'eKVt',	// t=type - text.kesTypeEach(characters, formula[, picture[, stretch]])
	p_KESTypeCharacters			= 'pKVe',	// e=thE characters to choose from (an argument)
	p_KESInk						= 'pKVj',	// j=how much ink (no letter of 'ink' was free) - text.kesInk
	e_KESColorsAt				= 'eKVl',	// l=coLours - pageItem.kesColorsAt(places)
	p_KESColorsPlaces			= 'pKVp',	// p=places (an argument)
	e_KESTaper					= 'eKVn',	// n=thiN and thick - pageItem.kesTaper(formula[, of]) (formula and of are kesWarp's)
	e_KESRecordWebP				= 'eKVo',	// o=recOrd - x.kesRecordWebP(to[, options][, quality][, lossless][, loops][, bounds]) (the first four are kesExportWebP's)
	p_KESRecordLoops				= 'pKVw',	// w=hoW many times round (an argument)
	e_KESRecordEnd				= 'eKVf',	// f=finish - app.kesRecordEnd()
	e_KESDots					= 'eKVb',	// b=beads - pageItem.kesDots(places) (places is kesColorsAt's "kes places")
	// app.kesPutEach (KESPutItems): page items put somewhere. Every argument is an earlier one: kesAddContent's
	// "kes items", kesColorsAt's "kes places".
	e_KESPutEach					= 'eKVi',	// i=items - app.kesPutEach(items, places)
	// RETIRED, not to be used again (registered with Adobe): 'eKVg' - app.kesFall.
	// app.kesDoPython: a Python script run from a script of another language (KESPythonLang::RunForScript).
	// The method's code stands beside the language's own enumerator ('nKMy'). Its other arguments are app.doScript's own -
	// p_WithArguments, p_UndoMode, p_UndoName, by InDesign's names for them.
	e_KESDoPython				= 'eKMy',	// y=pYthon - app.kesDoPython(script[, withArguments][, undoMode][, undoName])
	p_KESDoPythonScript			= 'pKIy',	// y=pYthon - its first argument: the script's text, or its file
	// A panel's own box on screen, read and written (KESDomGaps - IKESUiReader::PanelBox / SetPanelBox). Not
	// "kes bounds": that name is kesPixelHash's argument, an area of a page in the rulers' units.
	p_KESScreenBounds			= 'pKIU',	// U=boUnds on screen - [top, left, bottom, right] in screen pixels
	// A flat shape turned in space, and a solid made of it (KESFormulaPath), tag W. kesTurn's "of" is kesRoundPath's (p_KESRoundOf).
	e_KESTurn					= 'eKWt',	// t=turn - pageItem.kesTurn(angles[, scale[, of[, distance]]])
	p_KESTurnAngles				= 'pKWa',	// a=angles - [spin, tip, roll] in degrees, or the spin alone (an argument; kesSolid's too)
	p_KESTurnScale				= 'pKWs',	// s=scale - how many times as large, "kes zoom" (an argument; kesSolid's too - not
												//  kesPlot's "kes scale", 'pKVc', which is a length)
	p_KESTurnDistance			= 'pKWd',	// d=distance - how far the eye is (an argument; kesSolid's too)
	e_KESSolid					= 'eKWs',	// s=solid - group.kesSolid(of, thickness, angles[, zoom[, distance[, sides[, light[, tints]]]]])
	p_KESSolidThickness			= 'pKWt',	// t=thickness - how deep the solid is (an argument)
	// kesSolid's look, three arguments after its distance, each left out as before.
	p_KESSolidSides				= 'pKWc',	// c=colour - the sides' colour: a Swatch, or its name (an argument)
	p_KESSolidLight				= 'pKWl',	// l=light - where the light comes from: [x, y, z] (an argument)
	p_KESSolidTints				= 'pKWn',	// n=tiNts - the walls' tints: [with no light, facing it] (an argument; 't' is the thickness's)
	// SVG made InDesign's own paths (KESSvgPlace), the same tag W.
	e_KESPlaceSvg				= 'eKWp',	// p=place - page.kesPlaceSVG(source[, origin])
	p_KESSvgSource				= 'pKWg',	// g=svG - the SVG: its text, or its File (an argument, "kes source")
	p_KESSvgOrigin				= 'pKWo',	// o=origin - where its top-left goes, [x, y] as the rulers give it (an argument, "kes origin"
												//  - "kes at" is kesInflate's, another code)
	e_KESConvertSvg				= 'eKWv',	// v=vector - svg.kesConvertToPaths(): a placed SVG replaced by its paths where it stands
	// An existing page item moved into a group, onto a layer or into an empty frame (KESMoveInto), tag I.
	e_KESMoveInto				= 'eKIi',	// i=into - pageItem.kesMoveInto(into)
	p_KESMoveIntoTarget			= 'pKII',	// I=Into - where it goes (an argument, "kes into"; 'pKIi' is another's)
	// The list behind File > Open Recent (KESRecentFiles), tag E.
	p_KESRecentFiles				= 'pKEf',	// f=files - app.kesRecentFiles
	e_KESAddRecentFiles			= 'eKEa',	// a=add - app.kesAddRecentFiles(files)
	e_KESRemoveRecentFiles		= 'eKEr',	// r=remove - app.kesRemoveRecentFiles(files)
	p_KESRecentFilesFiles		= 'pKEF',	// F=Files - the files (an argument of both, "kes files"; the list itself is p_KESRecentFiles)
	p_KESPageReferences			= 'pKER',	// R=References - story / text .kesPageReferences
	// InDesign's own window (KESAppWindow), tag E.
	p_KESWindowBounds			= 'pKEB',	// B=Bounds - app.kesWindowBounds
	p_KESWindowState				= 'pKES',	// S=State - app.kesWindowState
	p_KESRememberWindowPlace		= 'pKEP',	// P=Place - app.kesRememberWindowPlace
	// The person's recent actions (KESRecentActions), tag E. kesRepeatAction's argument is "kes number" with
	//  p_KESNoteNumber's code: one name, one code.
	p_KESWatchActions			= 'pKEW',	// W=Watch - app.kesWatchActions
	p_KESRecentActions			= 'pKEA',	// A=Actions - app.kesRecentActions
	e_KESRepeatAction			= 'eKEp',	// p=Perform - app.kesRepeatAction([number]) ('eKEg' is retired, not to be used again)
	e_KESAfterRecentActionsChange	= 'eKEv',	// v=eVent - the event kesAfterRecentActionsChange
	// What InDesign skipped reading an IDML or a snippet (KESImportProblems), tag E. kesCheckFile's argument is
	//  "kes file" with p_KESPDFFile's code. ('pKEh' and 'eKEi' are not free: given to elements that are not in this build.)
	p_KESImportProblems			= 'pKEi',	// i=Import - app.kesImportProblems
	p_KESImportAlert				= 'pKEI',	// I=Import alert - app.kesImportAlert
	e_KESCheckFile				= 'eKEI',	// I=Import check - app.kesCheckFile(file)
	// What InDesign's reader said that is harmless, kept and said when asked for (KESImportProblems), tag E.
	p_KESImportMessages			= 'pKEd',	// d=Disclosed, all of it - app.kesImportMessages
	p_KESImportAlertHarmless		= 'pKEv',	// v=Verbose alert - app.kesImportAlertHarmless
	p_KESIncludeHarmless			= 'pKEV',	// V=Verbose - kesCheckFile's second argument, "kes include harmless"
	// A file checked against InDesign's own IDML schema (KESValidateFile), tag E. Its arguments are kesCheckFile's.
	e_KESValidateFile			= 'eKEV',	// V=Validate - app.kesValidateFile(file, [includeHarmless])
	// Page items bent along a line (KESBend), tag W. kesBendAlong's stretch and offset are kesPlot's and
	//  kesOffsetPath's (p_KESPlotStretch, p_KESOffsetAmount).
	e_KESBendAlong				= 'eKWb',	// b=bend - pageItem.kesBendAlong(line[, stretch[, level[, offset[, flip[, twist]]]]])
	e_KESBendAgain				= 'eKWa',	// a=again - pageItem.kesBendAgain([force])
	e_KESUnbend					= 'eKWu',	// u=unbend - pageItem.kesUnbend([force])
	e_KESBendAllAgain			= 'eKWA',	// A=All again - document.kesBendAllAgain()
	p_KESBent					= 'pKWB',	// B=Bent - pageItem.kesBent
	p_KESBendLine				= 'pKWL',	// L=Line - the line bent along (an argument, "kes line"; 'pKWl' is kesSolid's light)
	p_KESBendLevel				= 'pKWv',	// v=leVel - what of the item lies on the line (an argument, "kes level")
	p_KESBendFlip				= 'pKWi',	// i=flIp - the line followed from its end (an argument, "kes flip")
	p_KESBendTwist				= 'pKWw',	// w=tWist - half turns about the line (an argument, "kes twist")
	p_KESBendForce				= 'pKWF',	// F=Force - a change by hand written over (an argument of both, "kes force")
	// XSLT 3.0 and XQuery 3.1 over files (KESXsltDom), tag E. "kes source", "kes to" and "kes parameters" are other methods' too,
	//  with their codes.
	e_KESXSLT					= 'eKEX',	// X=Xslt - app.kesXSLT(source, [stylesheet], [to], [parameters])
	p_KESStylesheet				= 'pKEY',	// Y=stYlesheet - it (an argument, "kes stylesheet")
	e_KESXQuery					= 'eKEQ',	// Q=xQuery - app.kesXQuery(source, query, [to], [parameters])
	p_KESXQueryText				= 'pKEQ',	// Q=Query - it (an argument, "kes query text"; "kes query" is document.kesQuery's name)
	p_KESXSLTMessages			= 'pKEX',	// X=Xslt messages - app.kesXSLTMessages
	// What is in a PDF (KESPdfAsk), tag E. "kes file" and "kes pages" are other methods' too, with their codes.
	e_KESReadPDF				= 'eKEP',	// P=Pdf - app.kesReadPDF(file, question, [pages], [password])
	p_KESPDFQuestion			= 'pKEq',	// q=question - it (an argument, "kes question")
	p_KESPDFPassword			= 'pKEZ',	// Z=what the file is sealed with - it (an argument, "kes password")
	// What is in a Word, Excel or PowerPoint file (KESOfficeAsk), tag E. Its arguments are app.kesReadPDF's.
	e_KESReadOffice				= 'eKEO',	// O=Office - app.kesReadOffice(file, question)
	// A manuscript's ruby marks (KESRubyMarks), tag E.
	e_KESRubyMarks				= 'eKER',	// R=Ruby - story / document / text .kesRubyMarks()
	e_KESRubyFromMarks			= 'eKEA',	// A=Applied - story / document / text .kesRubyFromMarks([leave], [titles too])
	p_KESRubyLeave				= 'pKE3',	// 3=(the letters are taken) - it (an argument, "kes leave")
	p_KESRubyTitlesToo			= 'pKE4',	// 4 - it (an argument, "kes titles too")
	// An XML document checked against its DTD or a schema (KESXmlCheck), tag E.
	e_KESValidateXML			= 'eKEM',	// M=xMl - app.kesValidateXML(source, [schema])
	p_KESKeepLines				= 'pKEz',	// z=their words Zealously kept - book / document.kesUpdateReferences' argument, "kes keep lines"
	p_KESSchema					= 'pKEM',	// M=scheMa - it (an argument, "kes schema")
	// An XML made of a document, held against the document (KESXmlMatch), tag E.
	e_KESCompareXML				= 'eKEW',	// W=With the XML - document.kesCompareXML(source)
	// A PDF exported with settings of its own (KESExportPdf), and a picture out of a PDF (KESPdfAsk), tag E. "kes to" is p_KESExportTo's.
	e_KESExportPDF				= 'eKEE',	// E=Export - document / book.kesExportPDF(to, [settings], [preset], [interactive], [with layers], [without layers], [condition set])
	p_KESPDFSettings			= 'pKEE',	// E=its sEttings (an argument, "kes settings")
	p_KESPDFPreset				= 'pKED',	// D=the preset it begins from, Distiller's word (an argument, "kes preset")
	p_KESInteractive			= 'pKEJ',	// J=what Jumps when pressed (an argument, "kes interactive")
	p_KESWithLayers				= 'pKE6',	// 6 - the layers put in; the letters are all taken (an argument, "kes with layers")
	p_KESWithoutLayers			= 'pKE7',	// 7 - the layers left out (an argument, "kes without layers")
	p_KESConditionSet			= 'pKE8',	// 8 - the condition set shown in it (an argument, "kes condition set")
	e_KESExportPDFPicture		= 'eKEG',	// G=Graphic - app.kesExportPDFPicture(file, picture, to, [password])
	p_KESPDFPicture				= 'pKET',	// T=which picTure (an argument, "kes which picture")

	// Two PDFs held against each other (KESPdfAsk), tag E. The earlier one is "kes file", the pages are p_KESTaskPages's.
	e_KESComparePDF				= 'eKEf',	// f=two Files - app.kesComparePDF(file, other, [pages])
	p_KESPDFOther				= 'pKEa',	// a=held Against it (an argument, "kes other file")
	// The comments of a PDF put into the document (KESPdfComments), tag E. The file and its password are app.kesReadPDF's.
	e_KESImportPDFComments		= 'eKEN',	// N=Notes - document.kesImportPDFComments(file, [first page], [password])
	p_KESFirstPage				= 'pKE2',	// 2=TO which page the first one goes; the letters are all taken (an argument, "kes first page")
	// A picture engraved: lines that follow it and swell where it is dark (KESEngrave), tag W. "kes settings" is p_KESPDFSettings's.
	e_KESEngrave				= 'eKWe',	// e=engrave - pageItem.kesEngrave([settings[, guides]])
	p_KESEngraveGuides			= 'pKWf',	// f=flow - the paths the lines turn to follow (an argument, "kes guides")
	// The styles named, loaded from another document (KESImportStyles), tag E. "kes names" is p_KESCommandNames's, "kes from" p_KESTaskFrom's.
	e_KESImportStyles			= 'eKEi',	// i=import - document.kesImportStyles(format, from, names[, globalStrategy])
	p_KESImportFormat			= 'pKEK',	// K=Kind - its format, an ImportFormat ("kes format")
	p_KESImportGlobalStrategy	= 'pKEG',	// G=Global - a GlobalClashResolutionStrategy ("kes global strategy")
	// The rows selected in six panels (KESPanelSelection), tag E.
	p_KESSelectedSwatches		= 'pKEh',	// h=sHades - document.kesSelectedSwatches
	p_KESSelectedLayers			= 'pKEL',	// L=Layers - document.kesSelectedLayers
	p_KESSelectedHyperlinks		= 'pKEH',	// H=Hyperlinks - document.kesSelectedHyperlinks
	p_KESSelectedBookmarks		= 'pKE1',	// the bookmarks - document.kesSelectedBookmarks
	p_KESSelectedConditions		= 'pKEN',	// N=coNditions - document.kesSelectedConditions
	p_KESSelectedArticles		= 'pKE0',	// the articles - document.kesSelectedArticles
	p_KESSpineToo				= 'pKE5',	// (the letters are taken) - document.kesShortBleeds([spineToo]) (KESShortBleed; "kes spine too")
	// A tune and a signal (KESMusic), tag A=Audio.
	e_KESPlayMusic				= 'eKAm',	// m=music - app.kesPlayMusic(abc[, loop[, voice]])
	e_KESStopMusic				= 'eKAx',	// x=ends - app.kesStopMusic()
	e_KESPlaySound				= 'eKAs',	// s=sound - app.kesPlaySound(sound)
	p_KESMusicPlaying			= 'pKAp',	// p=playing - app.kesMusicPlaying
	p_KESAbc					= 'pKAa',	// a=abc - the tune (an argument, "kes abc")
	p_KESLoop					= 'pKAl',	// l=loop (an argument, "kes loop")
	p_KESVoice					= 'pKAv',	// v=voice (an argument, "kes voice")
	p_KESSound					= 'pKAw',	// w=which (an argument, "kes sound")
	// A tune's score (KESMusicScore). "kes origin" is p_KESSvgOrigin's, "kes width" p_KESWidth's.
	e_KESPlaceMusic				= 'eKAP',	// P=Place - page.kesPlaceMusic(abc[, origin[, width[, staffHeight[, font[, words]]]]])
	p_KESStaffHeight			= 'pKAh',	// h=height - from a staff's lowest line to its highest (an argument, "kes staff height")
	p_KESScoreFont				= 'pKAf',	// f=font - the words' (an argument, "kes font")
	p_KESPrintedName			= 'pKAn',	// n=name - page.kesPrintedName (KESVerifyShared)
	p_KESScoreWords				= 'pKAt'	// t=text - whether the words are set too (an argument, "kes words")
};

#endif // __KESScriptingDefs_h__
