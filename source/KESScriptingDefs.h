//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (KES): the four-character codes its script names have.
//
//  A script engine matches on the four characters, never on the C++ name beside them, so these are allocated centrally in
//  a registry and checked against four places before use: ScriptingDefs.h (Adobe's own, 7,253 lines),
//  GenericID.h, every Kohaku header, and the registry's RETIRED lines. Skipping the fourth is how a code that was deliberately
//  withdrawn gets handed out again.
//
//  The scheme is [kind][K][tag][member]; the first tag is 'M' (the later ones are noted where each begins). Kohaku MCP for Adobe
//  InDesign, where this code stood until 2026-12-22, has its own few in KESScriptingDefs.h, and the three both use are in
//  KESDoorID.h. Which plug-in declares a code changes nothing for a script.
//
//========================================================================================

#ifndef __KESScriptingDefs_h__
#define __KESScriptingDefs_h__

#include "KESDoorID.h"		// en_KESPython, p_KESMarkSeconds, p_KESPixelBounds

// Caption Setup's script objects (2026-11-01, KESCaptionPrefs.cpp). The COM names their CLSIDs give them are this plug-in's own.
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
	// A NAME INDESIGN'S OWN ENUMERATIONS HAVE TAKES INDESIGN'S CODE (2026-12-17). An IDML, a snippet or an ICML is read by
	// enumerator NAME ("Default", "None", "Normal", "Unknown", "Wavy"...) looked up across every enumeration, so the same name
	// under another code made InDesign read its own files wrong: a condition (UnderlineIndicatorAppearance="Wavy") was not made,
	// "Default" and "Unknown" were refused - which of the two codes won changing with the plug-ins loaded. One name has one code
	// among this plug-in's own too (circle, other). Checked against the enumerator names of InDesign's scripting type library.
	// THE FIXED WORDS AS ENUMERATIONS (2026-11-16): the types
	//  of KES's own, where InDesign has none that fits, and their members (KESEnumWords.cpp maps each to its word).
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
	en_KESShapeHelix                     = 'nKWx',	//   KesShapeName.HELIX (2026-11-16 night: x=heliX - a curve in space)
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
	en_KESDestinationStateUnknown        = 'Unkn',	//   KesDestinationState.UNKNOWN - a digit: the 52 letters of nKM? are all taken (2026-11-16)
	en_KESPlugInState                    = 'nKMP',	// KesPlugInState - the type
	en_KESPlugInStateLoaded              = 'nKML',	//   KesPlugInState.LOADED
	en_KESPlugInStateNotForThisProduct   = 'nKMF',	//   KesPlugInState.NOT_FOR_THIS_PRODUCT
	en_KESPlugInStateNotForThisFeatureSet = 'nKMr',	//   KesPlugInState.NOT_FOR_THIS_FEATURE_SET
	en_KESPlugInStateFailed              = 'nKME',	//   KesPlugInState.FAILED
	en_KESPlugInStateNotLoaded           = 'nKMg',	//   KesPlugInState.NOT_LOADED
	en_KESPlugInImportance               = 'nKMU',	// KesPlugInImportance - the type
	en_KESPlugInImportanceCritical       = 'nKMR',	//   KesPlugInImportance.CRITICAL
	en_KESPlugInImportanceDefault        = 'Dflt',	//   KesPlugInImportance.DEFAULT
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
	// 2026-11-25 - the plug-in list (KESPlugInManager): what a plug-in is, read from its file. The tag F's enumerators (no 'nKF?' stood
	// anywhere before).
	en_KESPlugInKind                     = 'nKFK',	// KesPlugInKind - the type
	en_KESPlugInKindRequired             = 'nKFr',	//   KesPlugInKind.REQUIRED - InDesign's own, .rpln
	en_KESPlugInKindAdobe                = 'nKFa',	//   KesPlugInKind.ADOBE - Adobe's, .apln: InDesign warns at its start when one is left out
	en_KESPlugInKindOther                = 'nKMY',	//   KesPlugInKind.OTHER - a third party's or one's own, .pln
	en_KESPlugInKindThis                 = 'nKFt',	//   KesPlugInKind.THIS - Kohaku Extend Scripting for Adobe InDesign's two
	en_KESKinsoku                        = 'nKDK',	// KesKinsoku - the type (2026-12-10; tag D - the letters of nKM? are all taken)
	en_KESKinsokuNone                    = 'none',	//   KesKinsoku.NONE
	en_KESKinsokuPushedIn                = 'nKDi',	//   KesKinsoku.PUSHED_IN
	en_KESKinsokuPushedOut               = 'nKDo',	//   KesKinsoku.PUSHED_OUT
	en_KESKinsokuHanging                 = 'nKDh',	//   KesKinsoku.HANGING
	en_KESKinsokuUnknown                 = 'Unkn',	//   KesKinsoku.UNKNOWN - not judged (2026-12-10, the use-it round: an error stopped a whole everyItem)
	// 2026-12-11 - InDesign's own window (KESAppWindow), tag E. kes words for the values: InDesign's own "normal" ('norm') is a
	//  word of many enumerations, and InDesign has no enumerator for a maximized or a minimized window.
	en_KESWindowStateKind                = 'nKEK',	// KesWindowStateKind - the type
	en_KESWindowStateNormal              = 'nKEn',	//   KesWindowStateKind.KES_NORMAL - neither maximized nor minimized
	en_KESWindowStateMaximized           = 'nKEx',	//   KesWindowStateKind.KES_MAXIMIZED
	en_KESWindowStateMinimized           = 'nKEi'	//   KesWindowStateKind.KES_MINIMIZED
};

// Method IDs
enum KESScriptMethods
{
	// The task-start copy is taken by a PERSON - Start Task Now on the menu - or by a script calling
	//  this; the MCP server takes none on its own. A method, not a property: "take it now" is a verb
	//  with an answer (the stamp), not a state to assign.
	e_KESTaskStart	= 'eKMs',	// e=method  K=Kohaku  M=MCP       s=task Start
	// Takes ruby off the text it is called on, all thirty attributes of it (on every text object).
	//  Published because a SCRIPT CANNOT DO IT: the DOM can write an
	//  override but never remove one, so rubyFlag=false leaves rubyType behind (measured).
	e_KESClearRuby	= 'eKMr',	// e=method  K=Kohaku  M=MCP       r=Ruby (clear it)
	// Caption Setup (2026-11-01, KESCaptionPrefs.cpp).
	e_KESAddCaptionLine						= 'eKMa',	// a=Add a caption line
	e_KESRemoveCaptionLine					= 'eKMd',	// d=Delete a caption line
	e_KESGetNumInfoProviders					= 'eKMn',	// n=Number of what a line's metadata can be
	e_KESGetInfoProviderDescriptionString	= 'eKMg',	// g=Get its description
	// A glyph with no character of its own put in, as the Glyphs panel does (2026-11-02, another plug-in's M9 proposal: changeGlyph cannot make
	//  one - measured there - and the test material was written in C++).
	e_KESInsertGlyph							= 'eKMi',	// i=Insert a glyph
	// assignment.kesAddContent(items) - the Assignments panel's Add to Assignment (2026-11-02, KESDomGaps.cpp).
	e_KESAddContent							= 'eKMc',	// c=Content
	e_KESTrial								= 'eKMt',	// t=Trial (run, then throw the step away)
	e_KESAfterTextChange						= 'eKMx',	// x=teXt changed (an event, not a method)
	e_KESKeyDown								= 'eKMh',	// h=a key Held now
	// app.kesPDFPageCount(file) - a PDF's pages, read from the file's own structure (KESPdfRead; 2026-11-03 - until 2026-11-12 InDesign's importer counted them, placing page after page).
	e_KESPDFPageCount						= 'eKMp',	// p=a PDF's Pages
	// app.kesInflate(file, to[, at][, length]) - a zlib stream standing in a file, inflated into another file (2026-11-12).
	e_KESInflate								= 'eKFz',	// z=zlib
	// app.kesPDFPageBoxes(file, page) / kesPDFSourcePages(file) - one page's boxes, and the InDesign pages an exported PDF's
	//  pages were made from (2026-11-12, KESPdfRead).
	e_KESPDFPageBoxes						= 'eKFb',	// b=Boxes
	e_KESPDFSourcePages						= 'eKFo'	// o=Origin
};

// Property IDs - and the methods' arguments, which are declared in 'p' form too (the AppleEvent model's and
// Adobe's own - BscME.fr's p_BscMEPara).
enum KESScriptProperties
{
	// TWO PROPERTIES ON Character, NOT ON Application (2026-09-03) - the first this plug-in
	//  puts anywhere but app. They answer about one character, so they belong to the character.
	p_KESRubyOn		= 'pKMn',	// p=property  K=Kohaku  M=MCP       n=ruby is oN (really, not rubyFlag)
	p_KESRubyBase	= 'pKMp',	// p=property  K=Kohaku  M=MCP       p=ruby Parent text
	// Caption Setup (2026-11-01, KESCaptionPrefs.cpp).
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
	// A font's measures (2026-11-01, KESFontMetrics.cpp).
	p_KESFontXHeight				= 'pKMx',	// x=X height
	p_KESFontCapHeight			= 'pKMH',	// H=cap Height
	p_KESFontAscent				= 'pKMU',	// U=Up from the baseline
	p_KESFontDescent				= 'pKMD',	// D=Down from the baseline
	p_KESFontEmBox				= 'pKME',	// E=Em box
	p_KESFontIcfBox				= 'pKMI',	// I=Ideographic character face box
	p_KESFontBoundingBox			= 'pKMX',	// X=bounding boX
	// kesInsertGlyph's argument (2026-11-02).
	p_KESGlyphID					= 'pKMG',	// G=Glyph ID
	// Where a table's cell or row stands, on Cell and Row (2026-11-02: the DOM has neither).
	p_KESParentPage				= 'pKMj',	// j=the page (p, P and the rest were taken)
	p_KESParentTextFrame			= 'pKMw',	// w=Where it is laid out
	// What the DOM cannot do and the user interface can (2026-11-02, KESDomGaps.cpp).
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
	// 'pKMJ' - kesTrial's argument until 2026-12-10 - is retired: kesTrial takes p_KESJob, not a second code under one name
	p_KESLastChange				= 'pKMW',	// W=What changed last in a story (kesAfterTextChange's value)
	p_KESPointer					= 'pKMO',	// O=where the pOinter is now
	p_KESKeyName					= 'pKMv',	// v=which key kesKeyDown is asked of
	// A table of contents and the style it was made from, both ways (2026-11-03; KESDomGaps.cpp).
	p_KESAppliedTOCStyle			= 'pKMV',	// V=the TOC style a story was made from (V, the last capital free)
	p_KESTOCStories				= 'pKMM',	// M=the stories Made from a TOC style
	p_KESPDFFile					= 'pKM0',	// 0=the file kesPDFPageCount counts (its argument; the letters are all taken)
	p_KESInflateAt				= 'pKFg',	// g=beGins - kesInflate's third argument: the byte of the file the stream begins at
	p_KESInflateLength			= 'pKFh',	// h=How many - its fourth: how many bytes of the file may belong to the stream
	p_KESPDFPageNumber			= 'pKFm',	// m=which page nuMber - kesPDFPageBoxes's second argument, counting from 1
	// Where a layout window's view is looking, read and written (2026-11-03, KohakuExtendScriptLayoutViewLocation).
	p_KESViewCenter				= 'pKM1',	// 1=the view's centre, [x, y] pasteboard points
	p_KESViewOrigin				= 'pKM2',	// 2=the view's top-left, [x, y] pasteboard points
	// A date text variable's Japanese era calendar (2026-11-03 - the dialog's check box).
	p_KESEmperorDate				= 'pKM3',	// 3=the Japanese era calendar on a date variable
	// The default composer - Preferences > Advanced Type > Default Composer, the root paragraph style's (2026-11-03).
	p_KESDefaultComposer			= 'pKM4',	// 4=the default composer of the application or a document
	// The text a PDF comment is attached to (2026-11-03).
	p_KESCommentText				= 'pKM5',	// 5=the text of the document a PDFComment is on
	p_KESCommentTarget			= 'pKM6',	// 6=what a PDFComment is on: its text, a page item or a page
	// A footnote's and an endnote's number as InDesign numbers it (2026-11-03) - the tag's last three.
	p_KESNoteNumber				= 'pKM7',	// 7=the number
	p_KESNoteNumberText			= 'pKM8',	// 8=as the reference in the text shows it
	p_KESNoteNumberInNote		= 'pKM9',	// 9=as the note itself shows it

	// THE SECOND TAG, D (2026-11-03): pKM? had three left (7, 8, 9).1 gives KIDMCP
	//  'D' too (measured unused: no 'xKD?' in source/ nor in the registry). The tools' features as the DOM (the ones a script
	//  user would find handy - text_focus's pins and keep's copies).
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
	// layoutWindow.kesItemAt(point[, locked]) - the page item at a point (2026-11-03, KESQHTPIOVS).
	e_KESItemAt					= 'eKDi',	// i=the Item at
	p_KESItemPoint				= 'pKDa',	// a=At: [x, y] pasteboard points, or [page, x, y] as app.kesPointer gives
	p_KESItemLocked				= 'pKDc',	// c=loCked: a locked item is taken too
	// hyperlink.kesAltText - the Hyperlink dialog's Accessibility > Alt Text (2026-11-03, KESHAT).
	p_KESAltText					= 'pKDx',	// x=alt teXt
	// paragraph/character/cell/table/object style.kesShortcut - the style options' Shortcut (2026-11-03, KESSS).
	p_KESShortcut				= 'pKDh',	// h=sHortcut
	// document.kesStyleForShortcut(shortcut) - the style a key applies now (2026-11-03, kesShortcut used as a script writer would:
	// two styles can hold one shortcut, and only the newer applies).
	e_KESStyleForShortcut		= 'eKDf',	// f=style For a shortcut
	p_KESShortcutKeys			= 'pKDy',	// y=the keYs
	// The Keyboard Shortcuts dialog's work as the DOM (2026-11-03, KESShortcut and the dialog read with KIDMCP: the DOM
	// has applyShortcutSet and nothing else - KESShortcutsDom.cpp).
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
	// A layout window split, and a document's layout windows in the order opened (2026-11-03, KES toggleSplitLayout,
	// isSplitLayoutViewShown and queryNthLayout - KESLayoutWindowsDom.cpp).
	p_KESSplit					= 'pKDv',	// v=split View
	e_KESLayoutWindow			= 'eKDo',	// o=in the Order opened
	p_KESOpenOrderIndex			= 'pKDi',	// i=the Index in that order (an argument)
	// The characters whose glyph the font lacks - InDesign's pink boxes - of a story (2026-11-04 - KESMissingGlyphs.cpp).
	p_KESMissingGlyphs			= 'pKDg',	// g=missing Glyphs
	p_KESMissingMarkGlyphs		= 'pKD6',	// 6: one of the last free in pKD?; the glyphs of ruby, kenten, bullets and paragraph numbers (2026-12-13)
	p_KESMissingFonts			= 'pKD7',	// 7: the next free in pKD?; the document's missing fonts as Find Font lists them (2026-12-18)
	// ('eKDg', 'pKDj', 'pKDq' and 'pKDu' were kesFindMissingGlyphs and its arguments layers, pasteboard and nonprinting - 2026-11-04
	// to 2026-12-13. RETIRED, NOT FREE: they are in the list registered with Adobe.)
	// app.kesShowCommandLog() - the command log's window opened from a script (2026-12-13 - Kohaku MCP for Adobe
	// InDesign's window, asked for through KESCaller::ShowCommandLog). eKDl was measured unused that day: not in this tree, nor among the registered codes.
	e_KESShowCommandLog			= 'eKDl',	// l=the Log
	// A page item's W and H as the Transform panel shows them - answered for an item anchored in overset text too (2026-11-04 - KESItemSize.cpp).
	p_KESWidth					= 'pKDW',	// W=Width
	p_KESHeight					= 'pKDH',	// H=Height
	// What the composer said of a line - InDesign's H&J and Keeps Violations highlights' values (2026-11-04 - KESLineViolations.cpp).
	p_KESHJViolation				= 'pKDJ',	// J=Justification violation, 0..100
	p_KESHyphenationViolation	= 'pKDY',	// Y=hYphenation violation
	p_KESKeepsViolation			= 'pKDK',	// K=Keeps violation
	p_KESTightness				= 'pKDT',	// T=Tightness
	// The feature-request forum's scripting category's asks a script cannot do at all, and KIDMCP did not have yet (2026-11-05):
	// every label of an object, the keys insertLabel put there with the Script Label panel's own (32098792 "Script Label Manager" -
	// extractLabel needs the key and nothing lists them - KESLabels.cpp);
	p_KESLabels					= 'pKDb',	// b=laBels
	// the pages selected in the Pages panel (37102387 "More Scripting Control over Panels, MenuItems, MouseEvents/Selections").
	p_KESSelectedPages			= 'pKDP',	// P=Pages selected
	// (Two asked for there needed nothing new: 45381406 "LayoutWindow to get and set view bounds" -
	//  kesViewOrigin and kesViewCenter are the rectangle's corner and centre, zoomPercentage with kesViewCenter sets it;
	//  41013220 "...also need a displayedPage field" - activePage follows the view in 21.0.2, measured: a scroll by
	//  kesViewCenter and three PageDown keys both took it to page 3.)
	// ...and one a script can do but badly (2026-11-05 - like W and H, complicated in a script, not impossible): whether
	// a line ends in a hyphen - the composer's own above all, which is no character of the text: a script
	// can only guess it from the words either side of the break; Find cannot find it.
	p_KESEndsWithHyphen			= 'pKDe',	// e=Ends with a hyphen
	// ...and what kinsoku did to a line and how far its characters stand outside the column (2026-12-10 - KESLineViolations; nothing in
	// the wax says the first and the kinsoku highlight colours by position).
	p_KESKinsoku					= 'pKWk',	// k=Kinsoku (tag W: pKDk is taken)
	p_KESAki						= 'pKWj',	// j=Japanese spacing (tag W: a and k taken) - text.kesAki
	p_KESOverhang				= 'pKDo',	// o=Overhang
	// ...a table cell's box as geometricBounds gives a rectangle's (a script duplicates the frame and turns the cell into
	// a graphic cell to measure it - KESTableWhere::RulerBox);
	p_KESGeometricBounds			= 'pKDG',	// G=Geometric bounds
	// ...and the Transform panel's X and Y - W and H's other two fields: where its reference point is, in the rulers' coordinates
	// (KESItemSize - the panel's own reference point read from the layout window).
	p_KESX						= 'pKD1',	// 1=the first of the two
	p_KESY						= 'pKD2',	// 2=the second
	// ...a placed image's own pixels (actualPpi x size spoils with a rotation or a shear) and an item's path length (a script
	// needs its own Bezier arithmetic) - KESItemFacts.
	p_KESPixelWidth				= 'pKD3',	// 3, 4=the image's pixels across and down
	p_KESPixelHeight				= 'pKD4',
	p_KESPathLength				= 'pKD5',	// 5=the path's length
	// RETIRED 2026-11-07, not to be used again: 'pKDI' (kmcpInternalStories), 'eKDI' (kmcpAddInternalStory), 'eKDR'
	// (kmcpRestoreInternalStories) and its argument 'pKDF' (kmcp idml) - the internal stories, taken out (a
	// script reading a table cell of a story no frame holds crashes InDesign; no way was found to shut every road to it).
	// story.kesChangeCounts / document.kesChangeCount (2026-11-06, capability catalog B-5 - has the story been edited since it
	// was last looked at, and the document's dirty flag) - numbers that only go up, compared with the ones read before.
	p_KESStoryChangeCount		= 'pKDm',	// m=modifications of a story (its text model's three counters)
	p_KESDocumentChangeCount		= 'pKDM',	// M=Modifications of a document (the commands that named it)
	// story.kesTaskStartContents (2026-11-06 - the task start's objects read from a script, its text first) -
	// a copy of the task start's text, never an object of its clone (KESTaskStartDom).
	p_KESTaskStartContents		= 'pKDO',	// O=the Origin's contents (the task start)
	// pageItem.kesContains(point[, part]) / pageItem.kesOverlaps(other) (2026-11-06 - hit tests and
	// geometry without drawing; KESGeometry). The point is kesItemAt's own parameter, p_KESItemPoint.
	e_KESContains				= 'eKDc',	// c=Contains
	p_KESContainsPart			= 'pKDp',	// p=the Part: "fill", "stroke" or "any"
	e_KESOverlaps				= 'eKDv',	// v=oVerlaps
	p_KESOverlapsOther			= 'pKDz',	// z=the other item (a letter still free)
	// where a text's caret stands (2026-11-06, KESCaret): the Info panel's X and Y there, and the caret as InDesign draws it
	p_KESCaret					= 'pKDr',	// r=caRet
	p_KESCaretLine				= 'pKDd',	// d=the caret as Drawn
	// the Links panel's selection (2026-11-06 - asked in 2009 and 2024, answered no)
	p_KESSelectedLinks			= 'pKDf',	// f=the linked Files selected
	// (2026-11-06) app.kesSendSelection() - the selection's queued messages sent now, as InDesign does at idle.
	e_KESSendSelection			= 'eKDs',	// s=Send the selection
	// (2026-11-06) app.kesClipboardText - the clipboard's text, read and set (ExtendScript has no clipboard of its own).
	p_KESClipboardText			= 'pKDV',	// V=what Ctrl+V pastes
	// (2026-11-24) app.kesDefaultsSize - how many bytes the file InDesign Defaults is (a script cannot measure it itself:
	// InDesign holds the file, and ExtendScript's File.length answers -1).
	p_KESDefaultsSize			= 'pKDZ',	// Z=siZe
	// (2026-11-06) story / document / text .kesSpellingErrors - the words InDesign's spelling record marks (KESSpelling.cpp).
	p_KESSpellingErrors			= 'pKDU',	// U=the wavy Underline
	// (2026-11-07) pageItem.kesOverride(page) - a master item overridden where InDesign's own UI puts it (KESMasterOverride.cpp).
	e_KESOverride				= 'eKDO',	// O=Override
	p_KESOverridePage			= 'pKDA',	// A=the page it is Applied onto (an argument)
	// (2026-11-07) THE THIRD BAND, I (pKD? had 8 left): the capability catalogue's picks of the day (the ones a
	//  script user would want). Taken after 'xKI?' counted 0 in source/ (and the SDK's ScriptingDefs.h, GenericID.h)
	//  and in the registry.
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
	// 2026-11-07 evening - KESHR's pixel hashes, put into this plug-in (KESPixelHash)
	e_KESPixelHash				= 'eKIh',	// h=hash - page.kesPixelHash([bounds], [dpi])
	e_KESPixelHashGrid			= 'eKIg',	// g=grid - page.kesPixelHashGrid([cols], [rows], [dpi])
	p_KESPixelDpi				= 'pKId',	// d=dpi - the resolution it is rendered at (an argument)
	p_KESGridCols				= 'pKIc',	// c=columns - tiles across (an argument)
	p_KESGridRows				= 'pKIr',	// r=rows - tiles down (an argument)
	// 2026-11-07 late night, unused paragraph styles deleted in one go (KESStyleUse)
	p_KESUseCount				= 'pKIn',	// n=number - paragraphStyle / characterStyle.kesUseCount
	// 2026-11-07 late night - the demos' documents named after each demo (document.name is read-only to a script)
	p_KESDocName					= 'pKIN',	// N=Name - document.kesName: an unsaved document's name, its window's title
	// 2026-11-07 late night, a document's word count (KESWordCount): the Info panel's counts
	p_KESWordCount				= 'pKIw',	// w=words - document / story.kesWordCount
	p_KESTextCounts				= 'pKIs',	// s=statistics - document / story.kesTextCounts, the 16 numbers
	// 2026-11-08, a placed Photoshop file's layer comps (KESLayerComps): Object Layer Options' Layer Comp
	p_KESLayerComps				= 'pKIL',	// L=Layer comps - image.kesLayerComps, [[name, comment], ...]
	p_KESLayerComp				= 'pKIa',	// a=applied - image.kesLayerComp, the comp shown
	// 2026-11-08 - an item's outline offset and its stroke outlined, which InDesign has neither of (KESOffsetPath)
	e_KESOffsetPath				= 'eKIo',	// o=offset - pageItem.kesOffsetPath(offset[, joins][, miterLimit])
	e_KESOutlineStroke			= 'eKIS',	// S=Stroke outlined - pageItem.kesOutlineStroke()
	p_KESOffsetAmount			= 'pKIf',	// f=oFfset - how far, out (+) or in (-) (an argument)
	p_KESOffsetJoins				= 'pKIj',	// j=joins - "miter", "round" or "bevel" (an argument)
	p_KESOffsetMiterLimit		= 'pKIm',	// m=miter limit (an argument)
	// 2026-11-08 - the character styles a paragraph's nested, nested line and GREP styles give its characters (KESRunInStyles)
	p_KESRunInStyles				= 'pKIe',	// e=nEsted - text / story.kesRunInStyles, [[text, [characterStyle, ...]], ...]
	// 2026-11-08 - a character's glyph as composed and the font it is drawn in (KESCharacterGlyph). Not 'pKMG': that code is
	// kesInsertGlyph's argument, named "kes glyph" - one code, one name.
	p_KESCharGlyphID				= 'pKIG',	// G=Glyph - character.kesGlyphID
	p_KESActualFont				= 'pKIA',	// A=Actual font - character.kesActualFont
	p_KESGlyphs					= 'pKID',	// D=Drawn - text / story.kesGlyphs, the glyphs of each character (2026-12-19, KESGlyphRuns)
	p_KESGlyphSubstitutions		= 'pKIE',	// E=Explained - text / story.kesGlyphSubstitutions, [[text, kind, glyphs, features, glyphOf], ...]
	e_KESGlyphAccess				= 'eKIG',	// G=Glyph - font.kesGlyphAccess(glyph): the characters and features that reach a glyph
	e_KESGlyphsOf				= 'eKIF',	// F=the Font's own glyphs - font.kesGlyphsOf(characters); its argument is p_KESTypeCharacters ("kes characters": one name, one code)
	// 2026-11-08 - where a text stands, line by line (KESCaret::LineBoxes). Not "kes bounds": that name is kesPixelHash's
	// argument ('pKIb') - one name, one code.
	p_KESLineBoxes				= 'pKIB',	// B=Boxes - text.kesLineBoxes, [[page, [y1, x1, y2, x2]], ...]
	// 2026-11-08 - whether what prints uses transparency (KESTransparency): a name of its own - pdf.kesHasTransparency ('pKIx')
	// says what a placed PDF holds, this what the spread, the page or the item uses.
	p_KESUsesTransparency		= 'pKIT',	// T=Transparency - spread / page / pageItem.kesUsesTransparency
	// 2026-11-08 - where a language's hyphenation breaks a word (KESLanguageWords; its argument is p_KESWord)
	e_KESHyphenate				= 'eKIH',	// H=Hyphenate - language.kesHyphenate(word)
	// 2026-11-08 - what of a text's formatting is its own, by the DOM's names (KESOverrides)
	p_KESOverrides				= 'pKIO',	// O=Overrides - text / story.kesOverrides, [[text, {property: value}], ...]
	// 2026-11-08 night - what scripting lacked, sorted against the DOM and the SDK (glyph sets have IDs and no headers in the SDK -
	// not public; the glyph and its font, the dictionary and the overrides were here already). Taken after each code counted 0 in
	// source/, the SDK's ScriptingDefs.h, the samples and the three registry tables (and 'pKIO' 1 - the count armed).
	e_KESTaskEnd					= 'eKIe',	// e=end - app.kesTaskEnd(): the task start let go, as task_diff action=done
	e_KESTaskChanges				= 'eKIC',	// C=Changes - app.kesTaskChanges(): every value since the task start (KESValuesTool)
	p_KESMiniSaveInterval		= 'pKIv',	// v=interVal - document / app.kesMiniSaveInterval (KESMiniSave)
	p_KESSpotChannels			= 'pKIp',	// p=plates - image.kesSpotChannels (KESItemFacts)
	p_KESSelectedPathPoints		= 'pKIS',	// S=Selected - app.kesSelectedPathPoints (KESPathPoints)
	p_KESPathPointSelected		= 'pKIk',	// k=picKed - pathPoint.kesSelected (KESPathPoints)
	// 2026-11-09 - what an IDML carries and scripting has no name for (the second net):
	// a value by its IDML name (KESIdmlValue; the name argument is p_KESToolName's "kes name" - one name, one code) and the
	// page's layout grid (KESLayoutGrid). Taken after each code counted 0 in source/ (the SDK's ScriptingDefs.h included).
	e_KESIdmlValue				= 'eKIV',	// V=Value - app.kesIdmlValue(object, name)
	e_KESSetIdmlValue			= 'eKIW',	// W=Write - app.kesSetIdmlValue(object, name, value)
	p_KESIdmlObject				= 'pKIQ',	// Q=the object Queried - their object argument
	p_KESIdmlValue				= 'pKIV',	// V=Value - kesSetIdmlValue's value argument
	p_KESUseMasterGrid			= 'pKIM',	// M=Master - page.kesUseMasterGrid
	p_KESGridStartingPoint		= 'pKIg',	// g=grid - page.kesGridStartingPoint
	// 2026-11-09 night - the command event (KESCommandEvents): a script told when a command it named has run.
	// Taken after each code counted 0 in source/ (the SDK's ScriptingDefs.h included).
	e_KESAfterCommand			= 'eKIA',	// A=After a command - the event kesAfterCommand
	e_KESWatchCommand			= 'eKIw',	// w=watch - app.kesWatchCommand(names)
	e_KESUnwatchCommand			= 'eKIu',	// u=unwatch - app.kesUnwatchCommand(names)
	p_KESCommandNames			= 'pKIz',	// z=the names given - their argument
	p_KESWatchedCommands			= 'pKIY',	// Y=what is watched - app.kesWatchedCommands
	p_KESLastCommand				= 'pKIJ',	// J=Job - document.kesLastCommand, what the event tells
	// 2026-11-16 night - the watch and the listener in one call. Taken after each code counted 0 in KESScriptingDefs.h and passed
	// the ScriptID check (the other plug-ins, Adobe's headers, the retired codes).
	e_KESOnCommand				= 'eKIn',	// n=oN - app.kesOnCommand(names, function)
	p_KESCommandHandler			= 'pKIh',	// h=handler - its function
	// 2026-12-11 - the click events (KESClickEvents): a person's double click and middle click on the layout. Card E; each code
	// passed the ScriptID check and counted 0 in the registry, each name 0 in every .fr.
	e_KESAfterDoubleClick		= 'eKEc',	// c=click - the event kesAfterDoubleClick
	e_KESAfterMiddleClick		= 'eKEm',	// m=middle - the event kesAfterMiddleClick
	p_KESLastClick				= 'pKEw',	// w=where - app.kesLastClick, what the two events tell
	// 2026-11-17 - the document index (KESIndex): a seventh card, E (Ears: a document's numbers, heard) - '?KE?' counted 0 in every header and plug-in of
	// source/ (the SDK's ScriptingDefs.h included) and in the registry before it was taken (Q is KESQHTPIOVS's, its codes not
	// in the registry - read the registry's card table first); each name counted 0 in every .fr.
	e_KESQuery					= 'eKEq',	// q=query - document.kesQuery(sql[, parameters])
	p_KESQuerySql				= 'pKEs',	// s=sql - its statement
	p_KESQueryParameters			= 'pKEp',	// p=parameters - its values for "?"
	e_KESIndexTable				= 'eKEt',	// t=table - document.kesIndexTable(table[, objects][, columns])
	e_KESXPath					= 'eKEx',	// x=xpath - document.kesXPath(expression) (2026-12-09)
	p_KESXPathExpression			= 'pKEx',	// x=xpath - its expression
	p_KESIndexTableName			= 'pKEn',	// n=name - the table's
	p_KESIndexObjects			= 'pKEo',	// o=objects - its rows, as steps from the document
	p_KESIndexColumns			= 'pKEc',	// c=columns - as paths
	// 2026-11-28 - where page items stand, asked of many at once (KESSpatial), and the layout windows held still for a
	// function (KESTrial::RunPlain). Card E; each code counted 0 here before it was taken and passed the ScriptID check.
	e_KESOverlappingItems		= 'eKEo',	// o=overlapping - document / pageItem.kesOverlappingItems([by][, stroke][, touch])
	e_KESNearestItems			= 'eKEn',	// n=nearest - pageItem.kesNearestItems([most][, reach])
	e_KESItemsLeaving			= 'eKEl',	// l=leaving - document.kesItemsLeaving([edge][, outsideToo][, stroke])
	e_KESDuplicateItems			= 'eKEd',	// d=duplicates - document.kesDuplicateItems([tolerance])
	e_KESWithViewsHeld			= 'eKEh',	// h=held - app.kesWithViewsHeld(job); its argument is p_KESJob
	p_KESJob						= 'pKEj',	// j=job - the function or script text of kesWithViewsHeld and of kesTrial (2026-12-10): one name, one code
	p_KESSpatialBy				= 'pKEb',	// b=by - "shape" or "bounds"
	p_KESSpatialStroke			= 'pKEk',	// k=stroKe - its width counts
	p_KESSpatialTouch			= 'pKEt',	// t=touch - an edge in common is enough
	p_KESSpatialMost				= 'pKEm',	// m=most - how many nearest
	p_KESSpatialReach			= 'pKEr',	// r=reach - none farther
	p_KESSpatialEdge				= 'pKEe',	// e=edge - "page", "bleed" or "slug"
	p_KESSpatialOutsideToo		= 'pKEu',	// u=oUtside too
	p_KESSpatialTolerance		= 'pKEl',	// l=toLerance
	// 2026-11-10 - a page, a spread or a page item written to an image file (KESImageExport). Taken after each code counted 0
	// in KESScriptingDefs.h and passed the ScriptID check (the other plug-ins, Adobe's headers, the retired codes).
	e_KESExportTIFF				= 'eKIT',	// T=TIFF - page / spread / pageItem.kesExportTIFF(to[, options][, colorSpace][, bounds])
	p_KESExportTo				= 'pKIF',	// F=the File written (its argument)
	p_KESExportOptions			= 'pKIX',	// X=eXport options - a record named as app.pngExportPreferences is (an argument)
	p_KESExportColorSpace		= 'pKIK',	// K=inKs or not - "RGB", "CMYK" or "Gray" (an argument)
	e_KESExportWebP				= 'eKIP',	// P=webP - page / spread / pageItem.kesExportWebP(to[, options][, quality][, lossless][, bounds])
	p_KESExportQuality			= 'pKIq',	// q=quality - 0 to 100 (an argument)
	p_KESExportLossless			= 'pKIZ',	// Z=zero loss - true: every pixel kept (an argument)
	// 2026-11-10 night - the capability catalogue's picks (KESUnicode, KESFontMetrics, KESPlugIns). A new tag, F (for the
	// Font's among them): pKM?, pKD? and pKI? are nearly full. Each passed the ScriptID check (the other plug-ins, Adobe's headers,
	// the retired codes).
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
	// 2026-12-11 - the underline InDesign draws by itself (KESFontMetrics). Capitals: the small letters of tag F are all taken.
	p_KESFontUnderlineOffset		= 'pKFU',	// U=Underline's place - font.kesUnderlineOffset
	p_KESFontUnderlineWeight		= 'pKFW',	// W=its Weight - font.kesUnderlineWeight
	p_KESPlugIns					= 'pKFp',	// p=plug-ins - app.kesPlugIns
	p_KESPlugInsWithData			= 'pKFd',	// d=data - document.kesPlugInsWithData
	// (the same night) page items as an SVG file, and a path smoothed (KESSvgExport, KESSmoothPath).
	e_KESExportSVG				= 'eKFs',	// s=SVG - pageItem.kesExportSVG(to[, with][, flatten]) (to is p_KESExportTo's "kes to")
	p_KESSvgWith					= 'pKFw',	// w=with - the other page items written into the same file (an argument)
	p_KESSvgFlatten				= 'pKFf',	// f=flatten - true: the SVG exporter's own flattened output (an argument)
	e_KESSmoothPath				= 'eKFm',	// m=sMooth - pageItem.kesSmoothPath([fidelity][, cornerAngle][, smoothing][, noiseLevel])
	p_KESSmoothFidelity			= 'pKFy',	// y=fidelitY - the point tolerance, in points (an argument)
	p_KESSmoothCorners			= 'pKFn',	// n=corNer - the corner angle threshold, in degrees (an argument)
	p_KESSmoothSmoothing			= 'pKFs',	// s=smoothing (an argument)
	p_KESSmoothNoise				= 'pKFo',	// o=nOise - the noise filter's passes (an argument)
	// (the same night) the EPUB export's three settings the DOM has no name for (KESEpubPrefs); an SVG's text as outlines;
	// a mark that prints, said by the method's name.
	p_KESEpubCoverAltText		= 'pKFt',	// t=alt Text - document.kesEpubCoverAltText
	p_KESEpubPageBreakSource		= 'pKFb',	// b=page Breaks - document.kesEpubPageBreakSource
	p_KESEpubPageBreakSourceText	= 'pKFx',	// x=its teXt - document.kesEpubPageBreakSourceText
	p_KESSvgOutlineText			= 'pKFu',	// u=oUtlines - kesExportSVG's fourth argument: the text as the shapes of its glyphs
	p_KESGraphicFonts			= 'pKFG',	// G=Graphic fonts - document.kesGraphicFonts (2026-11-18, KESItemFacts)
	// 2026-11-21 - every object of a document's database, by class and by the plug-in that owns it (KESPlugIns - capability
	// catalogue B-265). Letters free in both cases: no code here told from another by its case alone.
	p_KESObjectCounts			= 'pKFq',	// q=quantities - document.kesObjectCounts
	e_KESListObjects				= 'eKFl',	// l=list - document.kesListObjects([kind][, includeDeleted])
	p_KESListObjectsKind			= 'pKFe',	// e=each of a kind - its first argument: a class or a plug-in
	p_KESListObjectsIncludeDeleted	= 'pKFz',	// z=zapped - its second: the deleted objects still held too
	// 2026-11-25 - the plug-in list (KESPlugInManager). The methods' letters have no twin of the other case; the tag F's 26 small
	// letters were all taken, so the three properties are capitals beside a small letter of another meaning (as 'pKFG' beside 'pKFg').
	p_KESPlugInList				= 'pKFL',	// L=List - app.kesPlugInList
	e_KESPlugInDetails			= 'eKFd',	// d=details - app.kesPlugInDetails(name)
	p_KESPlugInName				= 'pKFN',	// N=Name - kesPlugInDetails' argument
	// RETIRED 2026-12-11, never to be given again (registered with Adobe): 'eKFx' kesTurnOffPlugIns, 'eKFi' kesTurnOnPlugIns,
	// 'pKFM' their argument, 'eKFv' kesShowInExplorer, 'eKFk' kesBackUpPlugInConfig - PluginConfig.txt and a copy of it are a
	// script's to write (a text file); this plug-in only reads it.
	// 2026-12-18 - a document's own task start, one held per document (KESTaskSource): its stamp. Its code stood nowhere in
	// source/ (every branch), the SDK's ScriptingDefs.h or the registry.
	p_KESTaskStartStamp			= 'pKFS',	// S=Stamp - document.kesTaskStartStamp
	// 2026-11-12 - paths out of arithmetic (KESFormulaPath). The tag V (Vector), the fifth of this plug-in's: no 'eKV?' or
	// 'pKV?' stood in source/ or in the registry (Adobe's one 'rKVP' is another kind, and codes tell capitals apart).
	e_KESPlot					= 'eKVp',	// p=plot - pageItem.kesPlot(formula[, scale][, stretch])
	p_KESPlotFormula				= 'pKVf',	// f=formula (an argument)
	p_KESPlotScale				= 'pKVc',	// c=sCale - how long one unit of the formula is (an argument; kesShape's too)
	p_KESPlotStretch				= 'pKVt',	// t=sTretch - the box filled both ways (an argument; kesShape's too)
	p_KESPlotBack				= 'pKWb',	// b=back - a curve in space's far part in another colour: on or off (an argument; kesShape's
												//  too - 2026-11-16 night, tag W: 'pKV?' had no letter of it free)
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
	// 2026-11-15 - app.kesPutEach / app.kesFall (KESPutItems): page items put somewhere, and let fall. Every argument is an
	// earlier one: kesAddContent's "kes items", kesColorsAt's "kes places", kesStyleEach's "kes formula", kmcpMark's
	// "kes seconds".
	e_KESPutEach					= 'eKVi',	// i=items - app.kesPutEach(items, places)
	e_KESFall					= 'eKVg',	// g=gravity - app.kesFall(items, formula, seconds)
	// 2026-11-15 - app.kesDoPython (app.kmcpDoPython until 2026-12-13): a Python script run from a script of another language
	// (KESPythonLang::RunForScript).
	// The method's code stands beside the language's own enumerator ('nKMy'). Its other arguments are app.doScript's own -
	// p_WithArguments, p_UndoMode, p_UndoName, by InDesign's names for them.
	e_KESDoPython				= 'eKMy',	// y=pYthon - app.kesDoPython(script[, withArguments][, undoMode][, undoName])
	p_KESDoPythonScript			= 'pKIy',	// y=pYthon - its first argument: the script's text, or its file
	// 2026-12-08 - a panel's own box on screen, read and written (KESDomGaps - IKESUiReader::PanelBox / SetPanelBox). Not
	// "kes bounds": that name is kesPixelHash's argument, an area of a page in the rulers' units.
	p_KESScreenBounds			= 'pKIU',	// U=boUnds on screen - [top, left, bottom, right] in screen pixels
	// 2026-11-16 - a flat shape turned in space, and a solid made of it (KESFormulaPath: kesTurn, kesSolid). The tag W, the
	// sixth of this plug-in's: no '?KW?' stood in source/ (the SDK's headers with it) or in the registry - measured the same day,
	// the same way finding the existing 'eKVr'. kesTurn's "of" is kesRoundPath's (p_KESRoundOf).
	e_KESTurn					= 'eKWt',	// t=turn - pageItem.kesTurn(angles[, scale[, of[, distance]]])
	p_KESTurnAngles				= 'pKWa',	// a=angles - [spin, tip, roll] in degrees, or the spin alone (an argument; kesSolid's too)
	p_KESTurnScale				= 'pKWs',	// s=scale - how many times as large, "kes zoom" (an argument; kesSolid's too - not
												//  kesPlot's "kes scale", 'pKVc', which is a length)
	p_KESTurnDistance			= 'pKWd',	// d=distance - how far the eye is (an argument; kesSolid's too)
	e_KESSolid					= 'eKWs',	// s=solid - group.kesSolid(of, thickness, angles[, zoom[, distance[, sides[, light[, tints]]]]])
	p_KESSolidThickness			= 'pKWt',	// t=thickness - how deep the solid is (an argument)
	// 2026-11-16 evening - kesSolid's look, three arguments after its distance, each left out as before.
	p_KESSolidSides				= 'pKWc',	// c=colour - the sides' colour: a Swatch, or its name (an argument)
	p_KESSolidLight				= 'pKWl',	// l=light - where the light comes from: [x, y, z] (an argument)
	p_KESSolidTints				= 'pKWn',	// n=tiNts - the walls' tints: [with no light, facing it] (an argument; 't' is the thickness's)
	// 2026-11-16 evening - SVG made InDesign's own paths (KESSvgPlace), the same tag W.
	e_KESPlaceSvg				= 'eKWp',	// p=place - page.kesPlaceSVG(source[, origin])
	p_KESSvgSource				= 'pKWg',	// g=svG - the SVG: its text, or its File (an argument, "kes source")
	p_KESSvgOrigin				= 'pKWo',	// o=origin - where its top-left goes, [x, y] as the rulers give it (an argument, "kes origin"
												//  - "kes at" is kesInflate's, another code)
	e_KESConvertSvg				= 'eKWv',	// v=vector - svg.kesConvertToPaths(): a placed SVG replaced by its paths where it stands
	// 2026-12-11 - an existing page item moved into a group, onto a layer or into an empty frame (KESMoveInto), tag I.
	e_KESMoveInto				= 'eKIi',	// i=into - pageItem.kesMoveInto(into)
	p_KESMoveIntoTarget			= 'pKII',	// I=Into - where it goes (an argument, "kes into"; 'pKIi' is another's)
	// 2026-12-11 - the list behind File > Open Recent (KESRecentFiles), tag E.
	p_KESRecentFiles				= 'pKEf',	// f=files - app.kesRecentFiles
	e_KESAddRecentFiles			= 'eKEa',	// a=add - app.kesAddRecentFiles(files)
	e_KESRemoveRecentFiles		= 'eKEr',	// r=remove - app.kesRemoveRecentFiles(files)
	p_KESRecentFilesFiles		= 'pKEF',	// F=Files - the files (an argument of both, "kes files"; the list itself is p_KESRecentFiles)
	p_KESPageReferences			= 'pKER',	// R=References - story / text .kesPageReferences (2026-12-11)
	// 2026-12-11 - InDesign's own window (KESAppWindow), tag E.
	p_KESWindowBounds			= 'pKEB',	// B=Bounds - app.kesWindowBounds
	p_KESWindowState				= 'pKES',	// S=State - app.kesWindowState
	p_KESRememberWindowPlace		= 'pKEP',	// P=Place - app.kesRememberWindowPlace
	// 2026-12-13 - the person's recent actions (KESRecentActions), tag E. kesRepeatAction's argument is "kes number" with
	//  p_KESNoteNumber's code: one name, one code.
	p_KESWatchActions			= 'pKEW',	// W=Watch - app.kesWatchActions
	p_KESRecentActions			= 'pKEA',	// A=Actions - app.kesRecentActions
	e_KESRepeatAction			= 'eKEp',	// p=Perform - app.kesRepeatAction([number]) ('eKEg' was kesMissingCharacters' - retired, never reused)
	e_KESAfterRecentActionsChange	= 'eKEv',	// v=eVent - the event kesAfterRecentActionsChange
	// 2026-12-17 - what InDesign skipped reading an IDML or a snippet (KESImportProblems), tag E. kesCheckFile's argument is
	//  "kes file" with p_KESPDFFile's code: one name, one code. ('pKEh' and 'eKEi' are the 2026-12-14 branches'.)
	p_KESImportProblems			= 'pKEi',	// i=Import - app.kesImportProblems
	p_KESImportAlert				= 'pKEI',	// I=Import alert - app.kesImportAlert
	e_KESCheckFile				= 'eKEI',	// I=Import check - app.kesCheckFile(file) (named kesCheckImport until 2026-12-17: the name read as if it imported)
	// 2026-12-18 - what InDesign's reader said that is harmless, kept and said when asked for (KESImportProblems), tag E.
	p_KESImportMessages			= 'pKEd',	// d=Disclosed, all of it - app.kesImportMessages
	p_KESImportAlertHarmless		= 'pKEv',	// v=Verbose alert - app.kesImportAlertHarmless
	p_KESIncludeHarmless			= 'pKEV',	// V=Verbose - kesCheckFile's second argument, "kes include harmless"
	// 2026-12-23 - a file checked against InDesign's own IDML schema (KESValidateFile), tag E. Its arguments are kesCheckFile's.
	e_KESValidateFile			= 'eKEV'	// V=Validate - app.kesValidateFile(file, [includeHarmless])
};

#endif // __KESScriptingDefs_h__
