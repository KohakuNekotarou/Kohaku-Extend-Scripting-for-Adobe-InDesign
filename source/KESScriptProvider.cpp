//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (model half)
//
//  Scripting: what this half publishes, served from ONE provider boss - Kohaku MCP for Adobe InDesign's own apart (below).
//
//  WHAT IS PUBLISHED IS THE Provider BLOCKS OF KES.fr: one Property / Method line there for each name a script sees.
//   The names are not listed here - a list kept in this comment fell behind the .fr three times.
//  THIS FILE IS THE RECEPTION. AccessProperty and HandleMethod find the module that answers a name - the include list
//   below says which module holds what - hand it the request, and throw its refusal to the script in its own words
//   (Throw / Thrown). A write to a read-only property is refused as InDesign refuses its own (RefuseWrite). What is
//   answered in this file itself is small, and private to the class: the task start's three, text.kesClearRuby and
//   kesInsertGlyph, the ruby and table-place reads, and a few of the application's properties.
//   A name retired leaves its ScriptID a grave in KESScriptingDefs.h; its code goes.
//  THE NAMES KOHAKU MCP FOR ADOBE INDESIGN HAS FOR ITSELF ARE NOT HERE (2026-12-21, KES split step 1b): app.kmcpPipe and the rest of kmcp...,
//   app.kesTypeUnits, and the gates on InDesign's own doScript and showDestination() are answered by a provider boss of
//   their own, KIDMCPMcpScriptProvider.cpp. This file is the scripting side's, which is to become a plug-in of its own and
//   may name nothing of the MCP side; the one line left that does is kesTaskEnd's call to the task gate (the split's step 2).
//
//  WHY THE DOM LIVES ON THE MODEL SIDE. The menu-bar column and the menu items are in the UI
//  half, and it would be shorter to publish their state from there. It would also be wrong: a UI
//  plug-in's bosses are nil - silently, with no warning - to
//  anything running on a background thread, so a property served from KIDMCPUI is a property that
//  disappears exactly when background work is what you are trying to observe. The model half is
//  reachable from everywhere, so this is where the DOM belongs.
//
//  ONE BOSS IS ENOUGH FOR MORE THAN ONE OBJECT, should this ever publish something that hangs
//  off a document or a story. A property lands on whatever Object stands BEFORE it in the .fr's
//  Provider block (guide vol1-11:1300, :1302), and the same boss may appear in several blocks
//  (:1237) - Adobe's own basicshape does it three times over kPageItemScriptProviderBoss
//  (BscShp.fr:370-404). Another plug-in split into two bosses on the opposite belief and folded them back
//  into one on 2026-08-15; there is no reason to make that mistake a second time.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IScript.h"
#include "IScriptEngine.h"			// whose engine asks for the clipboard's text
#include "IScriptErrorUtils.h"		// how the base class itself refuses a write to a read-only property
#include "IScriptRequestData.h"

// General includes:
#include "CScriptProvider.h"

// Project includes:
#include "KESID.h"
#include "KESScriptingDefs.h"
#include "KESScriptThrow.h"		// Throw / Thrown / RefuseWrite - how a refusal is said, shared with Kohaku MCP for Adobe InDesign's provider
#include "IKESUiReader.h"			// app.kesSendSelection - the UI half sends the selection (it is the panels' side)
#include "KESCaller.h"			// ShowCommandLog - app.kesShowCommandLog
#include "KESClipboard.h"			// app.kesClipboardText - the clipboard tool's reading and setting
#include "KESDefaultsSize.h"		// app.kesDefaultsSize - the size of the file InDesign Defaults
#include "KESBend.h"				// pageItem.kesBendAlong / kesBendAgain / kesUnbend / kesBent, document.kesBendAllAgain
#include "KESRubyText.h"			// text.kesClearRuby() / character.kesRubyOn / kesRubyBase
#include "KESRubyMarks.h"			// story / document / text .kesRubyMarks() / kesRubyFromMarks()
#include "KESTableWhere.h"		// cell.kesParentPage / kesParentTextFrame, and on a row
#include "KESDomGaps.h"			// QR codes, the front book and its selection, a panel's place, kesAddContent
#include "KESTrial.h"			// app.kesTrial(job)
#include "KESPythonLang.h"		// app.kesDoPython(script ...)
#include "KESTextEvents.h"		// story.kesLastChange
#include "KESImageExport.h"		// page / spread / pageItem .kesExportTIFF - a TIFF file of it
#include "KESShortcutsDom.h"		// the Keyboard Shortcuts dialog's work - menuAction.kesShortcuts, app.kesAllShortcuts ...
#include "KESLayoutWindowsDom.h"	// layoutWindow.kesSplit, document.kesLayoutWindow(n)
#include "KESShortBleed.h"		// document.kesShortBleeds
#include "KESPagePlace.h"			// pageItem.kesPageBounds, kesSetPageBounds
#include "KESSpatial.h"			// document / pageItem.kesOverlappingItems, kesNearestItems, kesItemsLeaving, kesDuplicateItems
#include "KESGeometry.h"			// pageItem.kesContains / kesOverlaps - hit tests and geometry without drawing
#include "KESMasterOverride.h"		// pageItem.kesOverride(page) - a master item overridden where InDesign's own UI puts it
#include "KESImportStyles.h"		// document.kesImportStyles(format, from, names) - the styles named, from another document
#include "KESPanelSelection.h"	// document.kesSelectedSwatches and its five siblings - six panels' selected rows
#include "KESMoveInto.h"			// pageItem.kesMoveInto(into) - into a group, onto a layer, into an empty frame (2026-12-11)
#include "KESOffsetPath.h"			// pageItem.kesOffsetPath / kesOutlineStroke
#include "KESRunInStyles.h"			// text / story.kesRunInStyles - what nested, nested line and GREP styles format
#include "KESCharacterGlyph.h"		// character.kesGlyphID / kesActualFont - the glyph drawn and its font
#include "KESTransparency.h"			// spread / page / pageItem.kesUsesTransparency - what flattening deals with
#include "KESIdmlValue.h"			// app.kesIdmlValue / kesSetIdmlValue - a value by its IDML name
#include "KESLayoutGrid.h"			// page.kesUseMasterGrid / kesGridStartingPoint
#include "KESCommandEvents.h"		// app.kesWatchCommand / kesUnwatchCommand / kesWatchedCommands, document.kesLastCommand
#include "KESIndexDom.h"			// document.kesQuery / kesIndexTable (2026-11-17)
#include "KESOverrides.h"			// text / story.kesOverrides - what of a text's formatting is its own
#include "KESCaret.h"			// text.kesCaret / kesCaretLine - where a text's caret stands
#include "KESMissingGlyphs.h"	// story.kesMissingGlyphs, kesMissingMarkGlyphs
#include "KESPageReferences.h"	// story / text .kesPageReferences
#include "KESCheckReferences.h"	// book / document.kesCheckReferences, kesUpdateReferences
#include "KESExportPdf.h"		// document / book.kesExportPDF - a PDF with settings of its own
#include "KESSpelling.h"		// story / document / text .kesSpellingErrors
#include "KESItemSize.h"		// pageItem.kesWidth / kesHeight
#include "KESLineViolations.h"	// line.kesHjViolation and its three siblings
#include "KESLabels.h"			// object.kesLabels
#include "KESItemFacts.h"		// image.kesPixelWidth / kesPixelHeight, pageItem.kesPathLength, pdf.kesHasTransparency / kesSpotColors
#include "KESStyleUse.h"		// paragraphStyle / characterStyle.kesUseCount (2026-11-07)
#include "KESVerifyShared.h"	// PrintedName - page.kesPrintedName
#include "KESWordCount.h"	// document / story.kesWordCount / kesTextCounts - the Info panel's counts (2026-11-07)
#include "KESLayerComps.h"	// image.kesLayerComps / kesLayerComp - a placed Photoshop file's layer comps (2026-11-08)
#include "KESMiniSave.h"		// document / app.kesMiniSaveInterval - how often recovery data is written (2026-11-08)
#include "KESPathPoints.h"	// app.kesSelectedPathPoints / pathPoint.kesSelected - the Direct Selection tool's points (2026-11-08)
#include "IDataBase.h"			// GetSysFile - document.kesName names only a document never saved (2026-11-07)
#include "IDocument.h"			// GetName - document.kesName
#include "IStringData.h"		// kSetDocNameCmdBoss carries the name here
#include "DocumentID.h"			// kSetDocNameCmdBoss
#include "DocFrameworkID.h"		// kDocumentScriptProviderBoss - document.save() handed on to InDesign's own provider
#include "KESPixelHash.h"		// page.kesPixelHash / kesPixelHashGrid (2026-11-07 evening)
#include "KESStoryLock.h"		// story.kesLocked - a story's text locked against editing (2026-11-07); Held
#include "KESStoryVertical.h"	// story.kesVertical - a story set vertically, in every language version (2026-11-12)
#include "GenericID.h"				// kObjectIsLockedError - InDesign's own "Object is locked"
#include "KESXRefState.h"		// crossReferenceSource.kesOutOfDate / kesDestinationState / kesUpdatedContents (2026-11-07)
#include "KESTableMove.h"		// row / column .kesMove / kesDuplicate (2026-11-07)
#include "KESLanguageWords.h"	// language.kesIsWordCorrect / kesSpellingSuggestions / kesSynonyms / kesAntonyms (2026-11-07)
#include "KESUnicode.h"			// app.kesUnicodeName / kesGuessEncoding (2026-11-10)
#include "KESPlugIns.h"			// app.kesPlugIns / document.kesPlugInsWithData (2026-11-10)
#include "KESRecentFiles.h"		// app.kesRecentFiles / kesAddRecentFiles / kesRemoveRecentFiles - File > Open Recent (2026-12-11)
#include "KESAppWindow.h"		// app.kesWindowBounds / kesWindowState / kesRememberWindowPlace - InDesign's own window (2026-12-11)
#include "KESRecentActions.h"	// app.kesWatchActions / kesRecentActions / kesRepeatAction - the person's recent actions (2026-12-13)
#include "KESImportProblems.h"	// app.kesImportProblems / kesImportAlert / kesCheckFile - what InDesign skipped reading an IDML or a snippet (2026-12-17)
#include "KESEngrave.h"			// pageItem.kesEngrave - a picture as engraving lines
#include "KESPlugInManager.h"	// app.kesPlugInList / kesPlugInDetails (2026-11-25)
#include "KESSvgExport.h"		// pageItem.kesExportSVG (2026-11-10)
#include "KESSvgPlace.h"		// page.kesPlaceSVG (2026-11-16)
#include "KESSmoothPath.h"		// pageItem.kesSmoothPath (2026-11-10)
#include "KESPutItems.h"			// app.kesPutEach (2026-11-15)
#include "KESFormulaPath.h"		// pageItem.kesPlot / kesShape / kesDrawPart / kesPointsAlong, app.kesShowNow / kesShapes (2026-11-12)
#include "KESFormulaText.h"		// text.kesStyleEach (2026-11-12)
#include "KESAki.h"				// text.kesAki (2026-12-11)
#include "KESGlyphRuns.h"			// text.kesGlyphs / kesGlyphSubstitutions (2026-12-19)
#include "KESPictureRaster.h"
#include "KESEpubPrefs.h"		// document.kesEpubCoverAltText and its two (2026-11-10)
#include "KESInksAt.h"			// page.kesInksAt(point) - the CMYK a point prints (2026-11-07)
#include "ScriptingID.h"			// kInvalidParameterError - a PDF that cannot be counted
#include "ITextModel.h"
#include "ITextScriptUtils.h"		// QueryTextModel / GetScriptTextRange - the text a script object stands for (basicme)
#include "Utils.h"
// text.kesInsertGlyph (2026-11-02) - SnpInsertGlyph's OPTION 5:
#include "CmdUtils.h"
#include "CreateObject.h"
#include "ErrorUtils.h"
#include "ICommand.h"
#include "ICommandSequence.h"
#include "IComposeScanner.h"
#include "IDrawingStyle.h"
#include "IPMFont.h"
#include "ITextAttrSpecialGlyph.h"
#include "ITextAttrUtils.h"
#include "ITextModelCmds.h"
#include "CJKID.h"					// kTextAttrOTFeatureListBoss (SnpInsertGlyph.cpp includes it for the same)
#include "IAttrReport.h"			// the glyph read back after the commands
#include "IFontLockingData.h"		// missing glyph protection off for the one apply
#include "TextAttrID.h"				// kTextAttrSpecialGlyphBoss
#include "TextChar.h"				// kTextChar_SpecialGlyph, kTextChar_NonRomanSpecialGlyph
#include "TextID.h"					// kCharAttrStrandBoss
#include "TextIterator.h"
#include "WideString.h"
#include <boost/shared_ptr.hpp>

#include <algorithm>				// std::replace - a font's name in a refusal
#include <sstream>					// ClearRuby's answer
#include <string>


// A refusal in words (Throw / Thrown) and a write to a read-only property refused (RefuseWrite) - shared with the MCP
// edition's own provider, so that a refusal reads the same whichever answers (KESScriptThrow.h).
using KESScriptThrow::Throw;
using KESScriptThrow::Thrown;
using KESScriptThrow::RefuseWrite;


/** Extends the scripting DOM with everything the model half publishes - the Provider blocks of KES.fr.

	PROPERTIES WHEREVER A PROPERTY WILL DO, like every other Kohaku plug-in's scripting surface:
	assigning arms or disarms, reading reports. One name is easier to remember than a verb/noun
	pair, and both directions of a property cover everything a test or a person needs.
	A method is a verb with an answer rather than a state to hold (KESScriptingDefs.h).

	In the debug build, you can set a breakpoint in AccessProperty() to step through the
	interaction between the script and this plug-in.

	@ingroup KES
*/
class KESScriptProvider : public CScriptProvider
{
public:
	/** Constructor.
		@param boss interface ptr from boss object on which this interface is aggregated.
	*/
	KESScriptProvider(IPMUnknown* boss) : CScriptProvider(boss) {}

	/** Destructor. Does nothing.
	*/
	~KESScriptProvider() {}

	/** Called when a provider can handle a property.
		@param propID identifies the ID of the property to handle.
		@param data identifies an interface pointer used to extract data.
		@param script identifies an interface pointer on the script object the request is against.
	*/
	virtual ErrorCode AccessProperty(ScriptID propID, IScriptRequestData* data, IScript* script);

	/** Called when a provider can handle a method.
		@param methodID identifies the method to handle.
		@param data identifies an interface pointer used to extract data.
		@param script identifies the script object the request is against.
	*/
	virtual ErrorCode HandleMethod(ScriptID methodID, IScriptRequestData* data, IScript* script);

	/** Rows' and columns' kesMove / kesDuplicate on a LIST (KESTableMove::MoveList - all in one command); every other method
		is the base class's loop (HandleMethod one by one). (story.remove() of an internal story, here 2026-11-06 to 2026-11-07, was
		taken out with the internal stories.) */
	virtual void HandleMethodOnObjects(ScriptID methodID, IScriptRequestData* data, const ScriptList& scriptList);

private:

	/** text.kesClearRuby() - every ruby attribute off the text this object stands for (any text object: text,
		character, word, line, paragraph - the provider names kTextObjectScriptElement, as basictextadornment's
		does). Returns what was cleared, or why nothing was. */
	ErrorCode ClearRuby(IScriptRequestData* data, IScript* script);

	/** text.kesInsertGlyph(glyph) - a glyph of the font applied there put in before this text, a glyph with no character of its
		own too (2026-11-02, another plug-in's M9 proposal: changeGlyph cannot make one). Returns what was put in, or why not. */
	ErrorCode InsertGlyph(IScriptRequestData* data, IScript* script);

	/** character.kesRubyOn / character.kesRubyBase - READ ONLY: whether a ruby a reader would see sits on this
		character, and the base text its run covers (KESRubyText::At). */
	ErrorCode AccessRuby(ScriptID propID, IScriptRequestData* data, IScript* script);

	/** cell.kesParentPage / kesParentTextFrame, and the same on a row - READ ONLY: where it is laid out
		(KESTableWhere::Locate), null when it is nowhere. */
	ErrorCode AccessTableWhere(ScriptID propID, IScriptRequestData* data, IScript* script);

	/** What the DOM cannot read and the user interface can - a QR code's kind, contents and colour, the book in front in the
		Book panel and a book's selected chapters, where a panel is - READ ONLY (KESDomGaps::Get). */
	ErrorCode AccessDomGap(ScriptID propID, IScriptRequestData* data, IScript* script);

	/** assignment.kesAddContent(items) - page items into an InCopy assignment (KESDomGaps::AddContent). */
	ErrorCode AddContent(IScriptRequestData* data, IScript* script);

	/** app.kesTrial(job): run it, throw its step away, hand back its value (KESTrial::RunForScript). */
	ErrorCode Trial(IScriptRequestData* data, IScript* script);
	/** app.kesDoPython(script[, withArguments][, undoMode][, undoName]) - a Python script run from a script of another
		language (KESPythonLang::RunForScript). */
	ErrorCode DoPython(IScriptRequestData* data, IScript* script);

	/** app.kesClipboardText (2026-11-06): the clipboard's text, read or set (KESClipboard::ScriptReadText / ScriptSetText);
		what cannot be done is thrown in words, nothing done. */
	ErrorCode AccessClipboardText(ScriptID propID, IScriptRequestData* data, IScript* script);
	/** app.kesDefaultsSize (2026-11-24): how many bytes the file InDesign Defaults is now (KESDefaultsSize::Bytes). */
	ErrorCode AccessDefaultsSize(ScriptID propID, IScriptRequestData* data, IScript* script);
};

/* CREATE_PMINTERFACE
   Binds the C++ implementation class onto its ImplementationID.
*/
CREATE_PMINTERFACE(KESScriptProvider, kKESScriptProviderImpl)


/* AccessProperty
*/
ErrorCode KESScriptProvider::AccessProperty(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	// ANYTHING NOT OURS GOES TO THE BASE CLASS, and that matters more than it looks: a provider
	// that answers kFailure for an ID it does not know breaks scripting on the object it is
	// attached to - and this one is attached to the application. The guide is blunt about the
	// value itself, too: "If it returns kFailure, you will get an assert" (vol1-11:456).
	//
	// NO nil CHECK ON data OR script. The framework touches both before it can reach us -
	// CScriptProvider::AccessProperties reads data->GetRequestInfo() and returns early on a nil
	// script (CScriptProvider.cpp:262-265) - so a check here is unreachable code whose only
	// possible return is the one value the guide singles out. Measured for another plug-in on 2026-08-18
	// and the same machinery serves this.
	switch (propID.Get())
	{
		case p_KESClipboardText:
			return this->AccessClipboardText(propID, data, script);
		case p_KESDefaultsSize:
			return this->AccessDefaultsSize(propID, data, script);

		case p_KESRubyOn:
		case p_KESRubyBase:
			return this->AccessRuby(propID, data, script);

		case p_KESParentPage:
		case p_KESParentTextFrame:
			return this->AccessTableWhere(propID, data, script);

		case p_KESGeometricBounds:
		{
			// cell.kesGeometricBounds (2026-11-05 - KESTableWhere::RulerBox): the cell's box as geometricBounds gives a
			// rectangle's, in the script's units; [] for a cell laid out nowhere. Read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptListData sides;
			PMRect box;
			if (KESTableWhere::RulerBox(script, box))
			{
				const PMReal values[4] = { box.Top(), box.Left(), box.Bottom(), box.Right() };
				for (int32 i = 0; i < 4; ++i)
				{
					ScriptData side;
					side.SetUnit(values[i], (i % 2 == 0) ? ScriptData::kYCoordinate : ScriptData::kXCoordinate, script, data->GetRequestContext());
					sides.push_back(side);
				}
			}
			data->AppendReturnData(script, propID, ScriptData(sides));
			return kSuccess;
		}

		case p_KESLastChange:
		{
			// story.kesLastChange - what kesAfterTextChange told last (KESTextEvents.cpp). Read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			KESTextEvents::LastChange(script, out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KESLastClick:			// app.kesLastClick (2026-12-11) - read-only
		case p_KESPointer:
		case p_KESQRCodes:
		case p_KESQRCodeType:
		case p_KESQRCodeContents:
		case p_KESQRCodeColor:
		case p_KESFrontBook:
		case p_KESSelectedBookContents:
		case p_KESPlacement:
		case p_KESIconic:
		case p_KESClosed:
		case p_KESScreenBounds:
		case p_KESAppliedTOCStyle:
		case p_KESTOCStories:
		case p_KESViewCenter:
		case p_KESViewOrigin:
		case p_KESStoryChangeCount:		// story.kesChangeCounts / document.kesChangeCount (2026-11-06) - read-only
		case p_KESDocumentChangeCount:
			return this->AccessDomGap(propID, data, script);

		case p_KESNoteNumber:
		case p_KESNoteNumberText:
		case p_KESNoteNumberInNote:
		{
			// footnote/endnote.kesNumber / kesNumberText / kesNoteNumberText (2026-11-03) - read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESDomGaps::NoteNumber(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KESPins:
		case p_KESKept:
		{
			// app.kesPins / app.kesKept (2026-11-03) - the names of the pins and of the copies; read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			return KESDomGaps::ToolInDom(propID, data, script, why);
		}

		case p_KESAltText:
		case p_KESShortcut:
		{
			// hyperlink.kesAltText and style.kesShortcut (2026-11-03, KohakuExtendScriptHyperlinkAltText and
			// KohakuExtendScriptStyleShortcut) - read and written by KESDomGaps, which appends the value; what it cannot take is
			// thrown in words.
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESAltText) ? KESDomGaps::AccessHyperlinkAltText(data, script, why)
																	   : KESDomGaps::AccessStyleShortcut(data, script, why);
			return Thrown(result, why);
		}

		case p_KESCommentText:
		case p_KESCommentTarget:
		{
			// pdfComment.kesText / kesTarget (2026-11-03) - read-only; KESDomGaps appends what the comment
			// is on, or null.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESDomGaps::CommentTarget(data, script, propID.Get() == p_KESCommentText, why);
			return Thrown(result, why);
		}

		case p_KESEmperorDate:
		case p_KESDefaultComposer:
		{
			// dateVariablePreference.kesEmperorDate and app/document.kesDefaultComposer (2026-11-03) - read and written by
			// KESDomGaps, which appends the value; what it cannot take is thrown in words.
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESEmperorDate) ? KESDomGaps::AccessEmperorDate(data, script, why)
																		   : KESDomGaps::AccessDefaultComposer(data, script, why);
			return Thrown(result, why);
		}

		case p_KESMissingGlyphs:
		{
			// story.kesMissingGlyphs (2026-11-04 - KESMissingGlyphs); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESMissingGlyphs::Get(data, script, why);
			return Thrown(result, why);
		}

		case p_KESMissingMarkGlyphs:
		{
			// story.kesMissingMarkGlyphs (2026-12-13 - KESMissingGlyphs: the glyphs of ruby, kenten, bullets and paragraph numbers); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESMissingGlyphs::GetMarks(data, script, why);
			return Thrown(result, why);
		}

		case p_KESPageReferences:
		{
			// story / text .kesPageReferences (2026-12-11 - KESPageReferences: from an index marker to its page reference); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESPageReferences::Get(data, script, why);
			return Thrown(result, why);
		}

		case p_KESSpellingErrors:
		{
			// story / document / text .kesSpellingErrors (2026-11-06 - KESSpelling: the words InDesign's spelling record marks); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESSpelling::Get(data, script, why);
			return Thrown(result, why);
		}

		case p_KESWidth:
		case p_KESHeight:
		case p_KESX:
		case p_KESY:
		{
			// pageItem.kesWidth / kesHeight (2026-11-04 - KESItemSize): the Transform panel's W and H;
			// and kesX / kesY (2026-11-05): its X and Y, where its reference point is. Written too (2026-11-10), as those
			// fields are typed in (KESItemSize::Set / SetXY).
			std::string why;
			const bool location = (propID.Get() == p_KESX || propID.Get() == p_KESY);
			const bool second = (propID.Get() == p_KESY || propID.Get() == p_KESHeight);
			const bool put = data->IsPropertyPut() ? true : false;
			const ErrorCode result = location ? (put ? KESItemSize::SetXY(data, script, second, why) : KESItemSize::GetXY(data, script, second, why))
											  : (put ? KESItemSize::Set(data, script, second, why) : KESItemSize::Get(data, script, second, why));
			return Thrown(result, why);
		}

		case p_KESHJViolation:
		case p_KESHyphenationViolation:
		case p_KESKeepsViolation:
		case p_KESTightness:
		case p_KESEndsWithHyphen:
		case p_KESKinsoku:
		case p_KESOverhang:
		{
			// line.kesHjViolation and its three siblings (2026-11-04 - KESLineViolations), and
			// kesEndsWithHyphen (2026-11-05): what the composer said of the line; kesKinsoku and kesOverhang (2026-12-10): what kinsoku
			// did to it and how far it stands outside its column; read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESLineViolations::Get(data, script, propID, why);
			return Thrown(result, why);
		}

		case p_KESCaret:
		case p_KESCaretLine:
		case p_KESLineBoxes:
		{
			// text.kesCaret / kesCaretLine (2026-11-06 - KESCaret): where the caret stands - the Info
			// panel's X and Y there, and the caret as InDesign draws it; text.kesLineBoxes (2026-11-08): the boxes selecting the
			// text highlights, line by line; read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESCaret) ? KESCaret::InfoPosition(data, script, why)
									 : (propID.Get() == p_KESLineBoxes) ? KESCaret::LineBoxes(data, script, why)
									 : KESCaret::Line(data, script, why);
			return Thrown(result, why);
		}

		case p_KESPixelWidth:
		case p_KESPixelHeight:
		case p_KESPathLength:
		case p_KESHasTransparency:
		case p_KESSpotColors:
		case p_KESSpotChannels:
		case p_KESGraphicFonts:		// (2026-11-18) document.kesGraphicFonts - read-only too
		case p_KESMissingFonts:		// (2026-12-18) document.kesMissingFonts - read-only too
		{
			// image.kesPixelWidth / kesPixelHeight and pageItem.kesPathLength (2026-11-05 - KESItemFacts), a placed PDF's
			// kesHasTransparency / kesSpotColors (2026-11-07, capability catalogue B-217) and a placed image's kesSpotChannels
			// (2026-11-08); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESItemFacts::Get(data, script, propID, why);
			return Thrown(result, why);
		}

		case p_KESDocName:
		{
			// document.kesName (2026-11-07 - the demos' documents named after each demo): the name; set, an unsaved
			// document's, through kSetDocNameCmdBoss (IDocument.h: "Third Party Developers should use a command (such as
			// kSetDocNameCmdBoss)" - another plug-in named its copies so from 2026-09-15 to 2026-10-26). One undo step.
			const UIDRef docRef = ::GetUIDRef(script);
			InterfacePtr<IDocument> doc(docRef, UseDefaultIID());
			IDataBase* const db = docRef.GetDataBase();
			if (doc == nil || db == nil)
				return kFailure;
			if (!data->IsPropertyPut())
			{
				PMString name;
				doc->GetName(name);
				name.SetTranslatable(kFalse);
				ScriptData out;
				out.SetPMString(name);
				data->AppendReturnData(script, propID, out);
				return kSuccess;
			}
			std::string why;
			ScriptData given;
			PMString name;
			if (data->ExtractRequestData(propID, given) != kSuccess || given.GetPMString(name) != kSuccess || name.IsEmpty())
				why = "kesName is a name - words, not empty";
			else if (db->GetSysFile() != nil)
				why = "a saved document's name is its file's - save it under another name to rename it";
			else
			{
				InterfacePtr<ICommand> cmd(CmdUtils::CreateCommand(kSetDocNameCmdBoss));
				InterfacePtr<IStringData> named(cmd, IID_ISTRINGDATA);
				if (cmd == nil || named == nil)
					why = "InDesign's command that names a document could not be made";
				else
				{
					cmd->SetItemList(UIDList(docRef));
					name.SetTranslatable(kFalse);
					named->Set(name);
					if (CmdUtils::ProcessCommand(cmd) != kSuccess)
						why = "InDesign did not name the document";
				}
			}
			return why.empty() ? kSuccess : Throw(kInvalidParameterError, why);
		}

		case p_KESBent:
			// pageItem.kesBent (KESBend): whether it remembers a shape it was bent from; read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			return KESBend::GetBent(propID, data, script);

		case p_KESUseCount:
		case p_KESWordCount:
		case p_KESTextCounts:
		{
			// paragraphStyle / characterStyle.kesUseCount (2026-11-07 - KESStyleUse): how many paragraphs or
			// characters of the document's text have the style; and document / story.kesWordCount / kesTextCounts (2026-11-07 - KESWordCount): the Info panel's counts. Read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESUseCount) ? KESStyleUse::Get(data, script, propID, why)
																		 : KESWordCount::Get(data, script, propID, why);
			return Thrown(result, why);
		}

		case p_KESLayerComps:
		case p_KESLayerComp:
		{
			// image.kesLayerComps / kesLayerComp (2026-11-08 - KESLayerComps): a placed Photoshop file's
			// layer comps, and the one it shows. The list is read-only.
			std::string why;
			ErrorCode result = kFailure;
			if (propID.Get() == p_KESLayerComps)
			{
				if (data->IsPropertyPut())
					return RefuseWrite(data, propID);
				result = KESLayerComps::GetComps(data, script, why);
			}
			else
				result = data->IsPropertyPut() ? KESLayerComps::SetApplied(data, script, why)
											   : KESLayerComps::GetApplied(data, script, why);
			return Thrown(result, why);
		}

		case p_KESMiniSaveInterval:
		case p_KESSelectedPathPoints:
		case p_KESPathPointSelected:
		{
			// document / app.kesMiniSaveInterval (2026-11-08 - KESMiniSave): how often the recovery data is written; and
			// app.kesSelectedPathPoints / pathPoint.kesSelected (KESPathPoints): the Direct Selection tool's points. All three
			// read and written; what cannot be done is thrown in words.
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESMiniSaveInterval) ? KESMiniSave::Access(data, script, why)
								   : (propID.Get() == p_KESSelectedPathPoints) ? KESPathPoints::AccessSelectedPoints(data, script, why)
																					: KESPathPoints::AccessPointSelected(data, script, why);
			return Thrown(result, why);
		}

		case p_KESUsesTransparency:
		{
			// spread / page / pageItem.kesUsesTransparency (2026-11-08 - KESTransparency), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESTransparency::Get(data, script, why);
			return Thrown(result, why);
		}

		case p_KESPlugIns:
		case p_KESPlugInsWithData:
		{
			// app.kesPlugIns / document.kesPlugInsWithData (2026-11-10 - KESPlugIns), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			if (propID.Get() == p_KESPlugIns)
				KESPlugIns::All(out);
			else
			{
				std::string why;
				if (!KESPlugIns::WithData(script, out, why))
					return Throw(kFailure, why);
			}
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KESPlugInList:
		{
			// app.kesPlugInList (2026-11-25 - KESPlugInManager: every plug-in, those left out at the next start too), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			KESPlugInManager::List(out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KESWatchActions:
		case p_KESRecentActions:
		{
			// app.kesWatchActions / kesRecentActions (2026-12-13 - KESRecentActions: the person's recent actions; the recording is
			//  the UI half's).
			if (propID.Get() == p_KESRecentActions && data->IsPropertyPut())
				return RefuseWrite(data, propID);
			if (!data->IsPropertyGet() && !data->IsPropertyPut())
				return CScriptProvider::AccessProperty(propID, data, script);
			std::string why;
			const ErrorCode result = KESRecentActions::Access(propID, data, script, why);
			if (result != kSuccess && !why.empty())
			{
				PMString text;
				text.SetUTF8String(std::string("kes: ") + why);
				text.SetTranslatable(kFalse);
				ErrorUtils::PMSetGlobalErrorCode(result, &text);
			}
			return result;
		}

		case p_KESImportProblems:
		case p_KESImportAlert:
		case p_KESImportMessages:
		case p_KESImportAlertHarmless:
		{
			// app.kesImportProblems / kesImportAlert (2026-12-17 - KESImportProblems: what InDesign skipped reading an IDML or a
			//  snippet; a person's warning after an open or a placing by hand), kesImportMessages / kesImportAlertHarmless (2026-12-18 -
			//  what is harmless, kept and said when asked for).
			if ((propID.Get() == p_KESImportProblems || propID.Get() == p_KESImportMessages) && data->IsPropertyPut())
				return RefuseWrite(data, propID);
			if (!data->IsPropertyGet() && !data->IsPropertyPut())
				return CScriptProvider::AccessProperty(propID, data, script);
			std::string why;
			const ErrorCode result = KESImportProblems::Access(propID, data, script, why);
			return Thrown(result, why);
		}


		case p_KESWindowBounds:
		case p_KESWindowState:
		case p_KESRememberWindowPlace:
		{
			// app.kesWindowBounds / kesWindowState / kesRememberWindowPlace (2026-12-11 - KESAppWindow: InDesign's own window).
			if (!data->IsPropertyGet() && !data->IsPropertyPut())
				return CScriptProvider::AccessProperty(propID, data, script);
			std::string why;
			const ErrorCode result = KESAppWindow::Access(propID, data, script, why);
			if (result != kSuccess && !why.empty())
			{
				PMString text;
				text.SetUTF8String(std::string("kes: ") + why);
				text.SetTranslatable(kFalse);
				ErrorUtils::PMSetGlobalErrorCode(result, &text);
			}
			return result;
		}

		case p_KESRecentFiles:
		{
			// app.kesRecentFiles (2026-12-11 - KESRecentFiles: the list behind File > Open Recent), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			KESRecentFiles::List(out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KESObjectCounts:
		{
			// document.kesObjectCounts (2026-11-21 - KESPlugIns: every object of its database, by class and owner), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			std::string why;
			if (!KESPlugIns::ObjectCounts(script, out, why))
				return Throw(kFailure, why);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KESShapes:
		{
			// app.kesShapes (2026-11-12 - KESFormulaPath), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			KESFormulaPath::Shapes(out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KESWatchedCommands:
		case p_KESLastCommand:
		{
			// app.kesWatchedCommands / document.kesLastCommand (2026-11-09 - KESCommandEvents), read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			ScriptData out;
			if (propID.Get() == p_KESWatchedCommands)
				KESCommandEvents::Watched(out);
			else
				KESCommandEvents::LastCommand(data, script, out);
			data->AppendReturnData(script, propID, out);
			return kSuccess;
		}

		case p_KESEpubCoverAltText:
		case p_KESEpubPageBreakSource:
		case p_KESEpubPageBreakSourceText:
		{
			// document.kesEpubCoverAltText / kesEpubPageBreakSource / kesEpubPageBreakSourceText (2026-11-10 - KESEpubPrefs), read
			// and written; what is refused is thrown in words.
			std::string why;
			const ErrorCode result = KESEpubPrefs::Access(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KESUseMasterGrid:
		case p_KESGridStartingPoint:
		{
			// page.kesUseMasterGrid / kesGridStartingPoint (2026-11-09 - KESLayoutGrid), read and written; what is refused is
			// thrown in words.
			std::string why;
			const ErrorCode result = KESLayoutGrid::Access(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KESPrintedName:
		{
			// page.kesPrintedName, read-only: what an automatic page number shows there (KESVerify::PrintedName).
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			const UIDRef page = ::GetUIDRef(script);
			InterfacePtr<IDocument> doc(page.GetDataBase(), page.GetDataBase() != nil ? page.GetDataBase()->GetRootUID() : kInvalidUID, UseDefaultIID());
			PMString printed;
			printed.SetUTF8String(KESVerify::PrintedName(doc, page.GetUID()));
			printed.SetTranslatable(kFalse);
			data->AppendReturnData(script, propID, ScriptData(printed));
			return kSuccess;
		}

		case p_KESCharGlyphID:
		case p_KESActualFont:
		{
			// character.kesGlyphID / kesActualFont (2026-11-08 - KESCharacterGlyph), read-only: the glyph drawn and its font.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESCharGlyphID) ? KESCharacterGlyph::GetGlyphID(data, script, why)
																	   : KESCharacterGlyph::GetActualFont(data, script, why);
			return Thrown(result, why);
		}

		case p_KESRunInStyles:
		case p_KESOverrides:
		{
			// text / story.kesRunInStyles (2026-11-08 - KESRunInStyles), read-only: the runs a paragraph's nested, nested line
			// and GREP styles format; kesOverrides (KESOverrides): what of its formatting is its own. What cannot be read is
			// thrown in words.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESRunInStyles) ? KESRunInStyles::Get(data, script, why)
																		   : KESOverrides::Get(data, script, why);
			return Thrown(result, why);
		}


		case p_KESSelectedSwatches:
		case p_KESSelectedLayers:
		case p_KESSelectedHyperlinks:
		case p_KESSelectedBookmarks:
		case p_KESSelectedConditions:
		case p_KESSelectedArticles:
		{
			// document.kesSelectedSwatches and its five siblings (KESPanelSelection): the rows selected in six of
			// InDesign's panels, read and written. What cannot be done is thrown in words.
			const int32 panel = (propID.Get() == p_KESSelectedSwatches) ? KESPanelSelection::kSwatches
							  : (propID.Get() == p_KESSelectedLayers) ? KESPanelSelection::kLayers
							  : (propID.Get() == p_KESSelectedHyperlinks) ? KESPanelSelection::kHyperlinks
							  : (propID.Get() == p_KESSelectedBookmarks) ? KESPanelSelection::kBookmarks
							  : (propID.Get() == p_KESSelectedConditions) ? KESPanelSelection::kConditions
																		   : KESPanelSelection::kArticles;
			std::string why;
			const ErrorCode result = KESPanelSelection::Access(data, script, panel, why);
			return Thrown(result, why);
		}

		case p_KESLabels:
		case p_KESSelectedPages:
		case p_KESSelectedLinks:
		{
			// The feature-request forum's scripting category's asks (2026-11-05): object.kesLabels (KESLabels, read-only) and
			// document.kesSelectedPages (KESLayoutWindowsDom). What cannot be read is thrown in words. document.kesSelectedLinks
			// (2026-11-06) and kesSelectedPages (2026-11-10) are written too: links and pages selected in their panels.
			if (data->IsPropertyPut() && propID.Get() != p_KESSelectedLinks && propID.Get() != p_KESSelectedPages)
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESLabels) ? KESLabels::Get(data, script, why)
								   : (propID.Get() == p_KESSelectedLinks) ? KESLayoutWindowsDom::SelectedLinks(data, script, why)
																		   : KESLayoutWindowsDom::SelectedPages(data, script, why);
			return Thrown(result, why);
		}

		case p_KESActionShortcuts:
		case p_KESShortcutContexts:
		case p_KESAllShortcuts:
		case p_KESShortcutSets:
		case p_KESSplit:
		{
			// The Keyboard Shortcuts dialog's lists (2026-11-03 - KESShortcutsDom; read-only) and layoutWindow.kesSplit (read and
			// written - KESLayoutWindowsDom); what cannot be read or done is thrown in words.
			const bool split = (propID.Get() == p_KESSplit);
			if (!split && data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = split ? KESLayoutWindowsDom::AccessSplit(data, script, why)
										   : KESShortcutsDom::Get(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KESLocked:
		{
			// story.kesLocked (2026-11-07, capability catalogue B-226 - KESStoryLock): read and written; what cannot be done is
			// thrown in words.
			std::string why;
			const ErrorCode result = KESStoryLock::Access(data, script, why);
			return Thrown(result, why);
		}

		case p_KESInk:
		{
			// text.kesInk (2026-11-12 - KESFormulaText): read-only; what cannot be read is thrown in words.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESFormulaText::Ink(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KESAki:
		{
			// text.kesAki (2026-12-11 - KESAki): read-only; what cannot be read is thrown in words.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESAki::Read(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KESGlyphs:
		case p_KESGlyphSubstitutions:
		{
			// text.kesGlyphs / kesGlyphSubstitutions (2026-12-19 - KESGlyphRuns): read-only; what cannot be read is thrown in words.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = (propID.Get() == p_KESGlyphs) ? KESGlyphRuns::Glyphs(propID, data, script, why) : KESGlyphRuns::Substitutions(propID, data, script, why);
			return Thrown(result, why);
		}

		case p_KESVertical:
		{
			// story.kesVertical (2026-11-12 - KESStoryVertical): read and written; what cannot be done is thrown in words.
			std::string why;
			const ErrorCode result = KESStoryVertical::Access(data, script, why);
			return Thrown(result, why);
		}

		case p_KESOutOfDate:
		case p_KESDestinationState:
		case p_KESUpdatedContents:
		{
			// crossReferenceSource.kesOutOfDate / kesDestinationState / kesUpdatedContents (2026-11-07, capability catalogue
			// B-208 - KESXRefState); read-only.
			if (data->IsPropertyPut())
				return RefuseWrite(data, propID);
			std::string why;
			const ErrorCode result = KESXRefState::Get(data, script, propID, why);
			return Thrown(result, why);
		}

		default:
			return CScriptProvider::AccessProperty(propID, data, script);
	}
}


/* AccessDefaultsSize
	app.kesDefaultsSize (2026-11-24), read only: the file's bytes now, as a real number (a whole number past 32 bits is no
	value ExtendScript takes). 0 while the file is not there.
*/
ErrorCode KESScriptProvider::AccessDefaultsSize(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	if (!data->IsPropertyGet())
		return CScriptProvider::AccessProperty(propID, data, script);
	long long bytes = 0;
	if (!KESDefaultsSize::Bytes(bytes))
		return Throw(kFailure, "the folder InDesign keeps its Defaults in was not found when InDesign started, so the file cannot be measured");
	ScriptData outputData;
	outputData.SetPMReal(static_cast<PMReal>(static_cast<double>(bytes)));
	data->AppendReturnData(script, propID, outputData);
	return kSuccess;
}


/* AccessClipboardText
	app.kesClipboardText (2026-11-06). Read: the clipboard's text in full, "" when it holds none. Set: the text put on it.
*/
ErrorCode KESScriptProvider::AccessClipboardText(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	std::string why;
	ErrorCode result = kSuccess;
	if (data->IsPropertyPut())
	{
		ScriptData value;
		PMString text;
		if (data->ExtractRequestData(propID, value) != kSuccess || value.GetPMString(text) != kSuccess)
		{
			why = "give the text to put on the clipboard, as a string";
			result = kInvalidParameterError;
		}
		else
		{
			text.SetTranslatable(kFalse);
			if (!KESClipboard::ScriptSetText(text.GetUTF8String(), why))
				result = kFailure;
		}
	}
	else if (data->IsPropertyGet())
	{
		std::string utf8;
		bool had = false;
		InterfacePtr<IScriptEngine> engine(data->GetRequestContext().QueryScriptEngine());
		if (!KESClipboard::ScriptReadText((engine != nil) ? std::string(engine->GetName().GetUTF8String()) : std::string(), utf8, had, why))
			result = kFailure;
		else
		{
			PMString out;
			out.SetUTF8String(utf8);
			out.SetTranslatable(kFalse);
			ScriptData outputData;
			outputData.SetWideString(WideString(out));
			data->AppendReturnData(script, propID, outputData);
		}
	}
	else
		return CScriptProvider::AccessProperty(propID, data, script);
	if (result != kSuccess)
		return Throw(result, why);
	return result;
}


/* HandleMethod
*/
void KESScriptProvider::HandleMethodOnObjects(ScriptID methodID, IScriptRequestData* data, const ScriptList& scriptList)
{
	if (methodID.Get() == e_KESMove || methodID.Get() == e_KESDuplicate)
	{
		// row / column .kesMove / kesDuplicate (2026-11-07, capability catalogue B-221 - KESTableMove): ALL OF THEM IN ONE
		//  COMMAND - one by one, each later object would still name the place it had before the first one moved. It answers each
		//  object itself, and says what it refuses in words.
		KESTableMove::MoveList(methodID, data, scriptList);
		return;
	}
	// (story.remove() of an internal story was taken here 2026-11-06 to 2026-11-07 - taken out with the internal stories.)
	if (methodID.Get() == e_Save)
	{
		// document.save() (2026-12-20, KESTrial::RefusesSaveCall): refused while a trial's or a read's step is open - the Save As
		//  dialog of a document never saved stands before any command the step could refuse. Otherwise InDesign's own provider
		//  answers, as it always did.
		if (KESTrial::RefusesSaveCall())
		{
			for (size_t i = 0; i < scriptList.size(); ++i)
				data->AppendReturnData(scriptList[i], methodID, kFailure);
			return;
		}
		InterfacePtr<IScriptProvider> native(::CreateObject2<IScriptProvider>(kDocumentScriptProviderBoss));
		if (native != nil)
		{
			native->HandleMethodOnObjects(methodID, data, scriptList);
			return;
		}
	}
	CScriptProvider::HandleMethodOnObjects(methodID, data, scriptList);
}

ErrorCode KESScriptProvider::HandleMethod(ScriptID methodID, IScriptRequestData* data, IScript* script)
{
	// Anything not ours goes to the base class, for the same reason AccessProperty does it: a
	// provider attached to the application object that refuses an unknown ID breaks scripting on
	// the application itself.
	if (methodID.Get() == e_KESOverride)
	{
		// pageItem.kesOverride(page) (2026-11-07 - KESMasterOverride); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESMasterOverride::Override(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESMoveInto)
	{
		// pageItem.kesMoveInto(into) (2026-12-11 - KESMoveInto); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESMoveInto::MoveInto(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESAddRecentFiles || methodID.Get() == e_KESRemoveRecentFiles)
	{
		// app.kesAddRecentFiles(files) / kesRemoveRecentFiles(files) (2026-12-11 - KESRecentFiles); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESAddRecentFiles) ? KESRecentFiles::Add(data, why) : KESRecentFiles::Remove(data, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESOffsetPath || methodID.Get() == e_KESOutlineStroke)
	{
		// pageItem.kesOffsetPath(offset[, joins][, miterLimit]) / kesOutlineStroke() (2026-11-08 - KESOffsetPath); what is
		// refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESOffsetPath) ? KESOffsetPath::Offset(data, script, why)
																		: KESOffsetPath::Outline(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESExportTIFF || methodID.Get() == e_KESExportWebP)
	{
		// page / spread / pageItem .kesExportTIFF(to, [options], [colorSpace]) and .kesExportWebP(to, [options], [quality],
		// [lossless]) (2026-11-10 - KESImageExport). What is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESImageExport::Export(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESResetWarningDialogs || methodID.Get() == e_KESIsWordCorrect || methodID.Get() == e_KESSpellingSuggestions
		|| methodID.Get() == e_KESSynonyms || methodID.Get() == e_KESAntonyms || methodID.Get() == e_KESHyphenate || methodID.Get() == e_KESInksAt
		|| methodID.Get() == e_KESPixelHash || methodID.Get() == e_KESPixelHashGrid)
	{
		// The capability catalogue's picks of 2026-11-07: app.kesResetWarningDialogs() (D-17 - KESDomGaps), a language's words
		// (B-249, B-250 - KESLanguageWords) and page.kesInksAt(point) (B-252 - KESInksAt). What is refused is thrown in words.
		std::string why;
		ErrorCode result = kFailure;
		if (methodID.Get() == e_KESResetWarningDialogs)
			result = KESDomGaps::ResetWarningDialogs(why);
		else if (methodID.Get() == e_KESInksAt)
			result = KESInksAt::At(data, script, why);
		else if (methodID.Get() == e_KESPixelHash || methodID.Get() == e_KESPixelHashGrid)
			result = KESPixelHash::Hash(methodID, data, script, why);
		else
			result = KESLanguageWords::Ask(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESExportSVG || methodID.Get() == e_KESSmoothPath)
	{
		// pageItem.kesExportSVG(to[, with][, flatten]) / kesSmoothPath(...) (2026-11-10 - KESSvgExport, KESSmoothPath); what is
		// refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESExportSVG) ? KESSvgExport::Export(methodID, data, script, why)
																		: KESSmoothPath::Smooth(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESTypeEach || methodID.Get() == e_KESColorsAt)
	{
		// text.kesTypeEach(characters, formula[, picture[, stretch]]) (KESFormulaText) / pageItem.kesColorsAt(places)
		// (KESPictureRaster) (2026-11-12); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESTypeEach) ? KESFormulaText::TypeEach(methodID, data, script, why)
																	  : KESPictureRaster::ColorsAt(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESStyleEach || methodID.Get() == e_KESColorFrom)
	{
		// text.kesStyleEach(formula) / kesColorFrom(picture[, shades]) (2026-11-12 - KESFormulaText); what is refused is
		// thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESStyleEach) ? KESFormulaText::StyleEach(methodID, data, script, why)
																		 : KESFormulaText::ColorFrom(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESRecordWebP || methodID.Get() == e_KESRecordEnd)
	{
		// x.kesRecordWebP(to...) / app.kesRecordEnd() (2026-11-12 - KESImageExport): an animated WebP of what kesShowNow
		// shows; what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESRecordWebP) ? KESImageExport::Record(methodID, data, script, why)
																		 : KESImageExport::RecordEnd(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESDots)
	{
		// pageItem.kesDots(places) (2026-11-12 - KESFormulaPath); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESFormulaPath::Dots(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESEngrave)
	{
		// pageItem.kesEngrave([settings[, guides]]) (KESEngrave); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESEngrave::Engrave(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESTaper)
	{
		// pageItem.kesTaper(formula[, of]) (2026-11-12 - KESFormulaPath); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESFormulaPath::Taper(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESWarp)
	{
		// pageItem.kesWarp(formula[, of]) (2026-11-12 - KESFormulaPath); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESFormulaPath::Warp(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESMorph || methodID.Get() == e_KESWorkOut || methodID.Get() == e_KESRoundPath || methodID.Get() == e_KESTurn
		|| methodID.Get() == e_KESSolid)
	{
		// pageItem.kesMorph(from, to, amount) / kesRoundPath(radius[, of]) / app.kesWorkOut(formula[, count]) (2026-11-12 -
		// KESFormulaPath), pageItem.kesTurn(angles[, zoom[, of[, distance]]]) and group.kesSolid(of, thickness, angles[, zoom[,
		// distance[, sides[, light[, tints]]]]]) (2026-11-16); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESMorph) ? KESFormulaPath::Morph(methodID, data, script, why)
								 : (methodID.Get() == e_KESRoundPath) ? KESFormulaPath::RoundPath(methodID, data, script, why)
								 : (methodID.Get() == e_KESTurn) ? KESFormulaPath::Turn(methodID, data, script, why)
								 : (methodID.Get() == e_KESSolid) ? KESFormulaPath::Solid(methodID, data, script, why)
																	  : KESFormulaPath::WorkOut(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESBendAlong || methodID.Get() == e_KESBendAgain || methodID.Get() == e_KESUnbend || methodID.Get() == e_KESBendAllAgain)
	{
		// pageItem.kesBendAlong(line[, stretch[, level[, offset[, flip[, twist]]]]]) / kesBendAgain([force]) / kesUnbend([force])
		// and document.kesBendAllAgain() (KESBend); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESBendAlong) ? KESBend::Along(methodID, data, script, why)
								 : (methodID.Get() == e_KESBendAgain) ? KESBend::Again(methodID, data, script, why)
								 : (methodID.Get() == e_KESUnbend) ? KESBend::Unbend(methodID, data, script, why)
																	  : KESBend::AllAgain(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESPlaceSvg || methodID.Get() == e_KESConvertSvg)
	{
		// page.kesPlaceSVG(source[, origin]) and svg.kesConvertToPaths() (2026-11-16 - KESSvgPlace): an SVG made InDesign's
		// own paths; what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESPlaceSvg) ? KESSvgPlace::Place(methodID, data, script, why)
																	  : KESSvgPlace::Convert(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESPlot || methodID.Get() == e_KESShape || methodID.Get() == e_KESDrawPart
		|| methodID.Get() == e_KESPointsAlong || methodID.Get() == e_KESShowNow)
	{
		// pageItem.kesPlot(formula...) / kesShape(name...) / kesDrawPart(from, to...) / kesPointsAlong(count) and
		// app.kesShowNow([milliseconds]) (2026-11-12 - KESFormulaPath); what is refused is thrown in words.
		std::string why;
		ErrorCode result = kFailure;
		if (methodID.Get() == e_KESDrawPart)
			result = KESFormulaPath::DrawPart(methodID, data, script, why);
		else if (methodID.Get() == e_KESPointsAlong)
			result = KESFormulaPath::PointsAlong(methodID, data, script, why);
		else if (methodID.Get() == e_KESShowNow)
			result = KESFormulaPath::ShowNow(methodID, data, script, why);
		else
			result = KESFormulaPath::Plot(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESPutEach)
	{
		// app.kesPutEach(items, places) (2026-11-15 - KESPutItems); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESPutItems::PutEach(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESUnicodeName || methodID.Get() == e_KESGuessEncoding)
	{
		// app.kesUnicodeName(character) / kesGuessEncoding(file) (2026-11-10 - KESUnicode); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESUnicodeName) ? KESUnicode::Name(methodID, data, script, why)
																		  : KESUnicode::GuessEncoding(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESListObjects)
	{
		// document.kesListObjects([kind][, includeDeleted]) (2026-11-21 - KESPlugIns: the database's objects one by one, ids
		// only); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESPlugIns::ListObjects(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESPlugInDetails)
	{
		// app.kesPlugInDetails(name) (2026-11-25 - KESPlugInManager): a name no plug-in has is thrown in words.
		std::string why;
		const ErrorCode result = KESPlugInManager::Details(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESQuery || methodID.Get() == e_KESIndexTable)
	{
		// document.kesQuery(sql[, parameters]) / kesIndexTable(table[, objects][, columns]) (2026-11-17 - KESIndex: the
		// document's numbers as SQL tables); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESQuery) ? KESIndexDom::Query(methodID, data, script, why)
																: KESIndexDom::IndexTable(methodID, data, script, why);
		return Thrown(result, why);
	}


	if (methodID.Get() == e_KESOnCommand)
	{
		// app.kesOnCommand(names, function) (2026-11-16 - KESCommandEvents): the watch and the listener in one call; what is
		// refused is thrown in words.
		std::string why;
		const ErrorCode result = KESCommandEvents::OnCommand(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESWatchCommand || methodID.Get() == e_KESUnwatchCommand)
	{
		// app.kesWatchCommand(names) / kesUnwatchCommand(names) (2026-11-09 - KESCommandEvents); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESCommandEvents::Watch(data, methodID.Get() == e_KESWatchCommand, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESIdmlValue || methodID.Get() == e_KESSetIdmlValue)
	{
		// app.kesIdmlValue(object, name) / kesSetIdmlValue(object, name, value) (2026-11-09 - KESIdmlValue): a value by its
		// IDML name through InDesign's own IDML export / import DOM; what cannot be read or written is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESIdmlValue) ? KESIdmlValue::Get(data, script, why)
																		 : KESIdmlValue::Set(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESContains || methodID.Get() == e_KESOverlaps)
	{
		// pageItem.kesContains(point[, part]) / kesOverlaps(other) (2026-11-06) - KESGeometry; what
		// cannot be answered is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESContains) ? KESGeometry::Contains(data, script, why)
																	  : KESGeometry::Overlaps(data, script, why);
		return Thrown(result, why);
	}


	if (methodID.Get() == e_KESClearRuby)
		return this->ClearRuby(data, script);

	if (methodID.Get() == e_KESRubyMarks || methodID.Get() == e_KESRubyFromMarks)
	{
		// story / document / text .kesRubyMarks() and .kesRubyFromMarks([leave], [titles too]) (KESRubyMarks).
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESRubyMarks) ? KESRubyMarks::List(data, script, why)
																	 : KESRubyMarks::Make(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESInsertGlyph)
		return this->InsertGlyph(data, script);

	if (methodID.Get() == e_KESAddContent)
		return this->AddContent(data, script);

	if (methodID.Get() == e_KESTrial)
		return this->Trial(data, script);

	if (methodID.Get() == e_KESDoPython)
		return this->DoPython(data, script);

	if (methodID.Get() == e_KESItemAt || methodID.Get() == e_KESStyleForShortcut)
	{
		// layoutWindow.kesItemAt(point[, locked]) and document.kesStyleForShortcut(shortcut) (2026-11-03 - KESDomGaps::ItemAt,
		// StyleForShortcut); what they cannot take is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESItemAt) ? KESDomGaps::ItemAt(data, script, why)
																	: KESDomGaps::StyleForShortcut(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESPin || methodID.Get() == e_KESPinned || methodID.Get() == e_KESUnpin
		|| methodID.Get() == e_KESKeep || methodID.Get() == e_KESPutBack || methodID.Get() == e_KESDropKept)
	{
		// The tools' pins and copies as the DOM (2026-11-03 - KESDomGaps::ToolInDom); what it cannot take is thrown in words.
		std::string why;
		const ErrorCode result = KESDomGaps::ToolInDom(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESAddShortcut || methodID.Get() == e_KESRemoveShortcut || methodID.Get() == e_KESActionIDForShortcut
		|| methodID.Get() == e_KESNewShortcutSet || methodID.Get() == e_KESDeleteShortcutSet || methodID.Get() == e_KESLayoutWindow)
	{
		// The Keyboard Shortcuts dialog's Assign, Remove, Currently Assigned to, New Set and Delete Set (2026-11-03 -
		// KESShortcutsDom) and document.kesLayoutWindow(n) (KESLayoutWindowsDom); what cannot be done is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESLayoutWindow) ? KESLayoutWindowsDom::LayoutWindowInOrder(data, script, why)
																		 : KESShortcutsDom::Call(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESKeyDown)
	{
		// app.kesKeyDown(key) - held now (KESDomGaps::KeyDown); a name that names no key is thrown in words.
		bool down = false;
		std::string why;
		const ErrorCode result = KESDomGaps::KeyDown(data, down, why);
		if (result != kSuccess)
			return Throw(result, why);
		ScriptData out;
		out.SetBoolean(down ? kTrue : kFalse);
		data->AppendReturnData(script, methodID, out);
		return kSuccess;
	}

	if (methodID.Get() == e_KESSendSelection)
	{
		// app.kesSendSelection() (2026-11-06): the selection's queued messages sent now, so a panel read in this same script
		//  follows the selection it made (the Links panel did not till the call ended - suite linkspanel). The UI half does it
		//  (IKESUiReader::SendSelection): it is the panels' side, and the model half must not drive the UI.
		InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
		if (ui == nil)
			return Throw(kFailure, "the UI half (KohakuExtendScriptingUI) is not loaded - there are no panels to send the selection to");
		std::string why;
		if (!ui->SendSelection(why))
			return Throw(kFailure, why);
		return kSuccess;
	}

	if (methodID.Get() == e_KESCheckFile)
	{
		// app.kesCheckFile(file) (2026-12-17 - KESImportProblems): the file read as InDesign reads it, nothing kept; the lines
		//  of what was skipped returned.
		std::string why;
		const ErrorCode result = KESImportProblems::Check(data, script, why);
		return Thrown(result, why);
	}


	if (methodID.Get() == e_KESImportStyles)
	{
		// document.kesImportStyles(format, from, names[, globalStrategy]) (KESImportStyles); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESImportStyles::ImportStyles(data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESRepeatAction)
	{
		// app.kesRepeatAction([number]) (2026-12-13 - KESRecentActions): a row of the person's recent actions done again by the UI
		//  half, as a press of its row did. false, not an error, for a row that cannot be done: a key's script would warn each time.
		std::string why;
		const ErrorCode result = KESRecentActions::Repeat(data, script, why);
		if (result != kSuccess)
			return Throw(result, why.empty() ? std::string("the recent action could not be asked for") : why);
		return kSuccess;
	}

	if (methodID.Get() == e_KESShowCommandLog)
	{
		// app.kesShowCommandLog() (2026-12-13): the command log's window opened, or brought to the front - from a script, as the
		//  the menu item of Kohaku MCP for Adobe InDesign opens it. The window is that plug-in's (KESCaller::ShowCommandLog).
		std::string why;
		if (!KESCaller::ShowCommandLog(why))
			return Throw(kFailure, why.empty() ? std::string("the command log's window could not be opened") : why);
		return kSuccess;
	}


	if (methodID.Get() == e_KESOverlappingItems || methodID.Get() == e_KESNearestItems || methodID.Get() == e_KESItemsLeaving
		|| methodID.Get() == e_KESDuplicateItems || methodID.Get() == e_KESShortBleeds)
	{
		// Where page items stand, asked of many at once (2026-11-28 - KESSpatial); what is refused is thrown in words.
		std::string why;
		ErrorCode result;
		if (methodID.Get() == e_KESOverlappingItems)
			result = KESSpatial::OverlappingItems(methodID, data, script, why);
		else if (methodID.Get() == e_KESNearestItems)
			result = KESSpatial::NearestItems(methodID, data, script, why);
		else if (methodID.Get() == e_KESItemsLeaving)
			result = KESSpatial::ItemsLeaving(methodID, data, script, why);
		else if (methodID.Get() == e_KESShortBleeds)
			result = KESShortBleed::Find(methodID, data, script, why);
		else
			result = KESSpatial::DuplicateItems(methodID, data, script, why);
		if (result != kSuccess)
			return Throw(result, why.empty() ? std::string("it could not be asked") : why);
		return result;
	}

	if (methodID.Get() == e_KESPageBounds || methodID.Get() == e_KESSetPageBounds)
	{
		// Where an item stands on its page (KESPagePlace); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESPageBounds) ? KESPagePlace::Read(methodID, data, script, why)
																	  : KESPagePlace::Put(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESExportPDF)
	{
		// document / book.kesExportPDF(to, [settings], [preset], [interactive]) (KESExportPdf); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = KESExportPdf::Export(methodID, data, script, why);
		return Thrown(result, why);
	}

	if (methodID.Get() == e_KESCheckReferences || methodID.Get() == e_KESUpdateReferences)
	{
		// book / document.kesCheckReferences(), kesUpdateReferences() (KESCheckReferences); what is refused is thrown in words.
		std::string why;
		const ErrorCode result = (methodID.Get() == e_KESCheckReferences) ? KESCheckReferences::Check(methodID, data, script, why)
																		 : KESCheckReferences::Update(methodID, data, script, why);
		if (result != kSuccess)
			return Throw(result, why.empty() ? std::string("the references could not be asked") : why);
		return result;
	}

	if (methodID.Get() == e_KESWithViewsHeld)
	{
		// app.kesWithViewsHeld(job, undoName) (2026-11-28): the layout windows told not to draw while the job runs, put back
		//  where they were looking and drawn once after it (2026-12-02). The UI half holds them (IKESUiReader::HoldLayoutViews
		//  - windows are its side); the job runs here, as one undo step, in the engine of the script that called
		//  (KESTrial::RunPlain).
		ScriptData job;
		ErrorCode result = data->ExtractRequestData(p_KESJob, job);
		if (result != kSuccess)
		{
			Utils<IScriptErrorUtils> scriptErrorUtils;
			return scriptErrorUtils.Exists() ? scriptErrorUtils->SetMissingRequiredParameterErrorData(data, p_KESJob) : result;
		}
		// (2026-12-02) the one undo step the function's changes make, named as app.doScript's (InDesign's own parameter, as
		//  kesDoPython takes it); "Script" as there when none is given.
		ScriptData nameData;
		PMString undoName;
		if (data->ExtractRequestData(p_UndoName, nameData) == kSuccess && !nameData.IsEmpty())
			(void)nameData.GetPMString(undoName);
		if (undoName.IsEmpty())
			undoName = PMString("Script");
		undoName.SetTranslatable(kFalse);
		InterfacePtr<IKESUiReader> ui(GetExecutionContextSession(), UseDefaultIID());
		std::string why;
		ScriptData value;
		if (ui == nil)
		{
			why = "the UI half (KohakuExtendScriptingUI) is not loaded - there are no windows to hold";
			result = kFailure;
		}
		else
		{
			// Let go whatever happens: an exception out of the job's run is caught by the crossing, past this scope. LET GO =
			//  PUT BACK (2026-12-02): each layout window open now is shown again where it was looking (HoldLayoutViews says how).
			struct Held
			{
				IKESUiReader* const fUi;
				explicit Held(IKESUiReader* ui) : fUi(ui) { fUi->HoldLayoutViews(true); }
				~Held() { fUi->HoldLayoutViews(false); }
			};
			const Held held(ui);
			result = KESTrial::RunPlain(data, job, undoName, value, why);
		}
		if (result != kSuccess)
			return Throw(result, why.empty() ? std::string("the function could not be run") : why);
		data->AppendReturnData(script, methodID, value);
		return kSuccess;
	}

	return CScriptProvider::HandleMethod(methodID, data, script);
}


/* Trial
   app.kesTrial(job) - the job run and its step thrown away (KESTrial::RunForScript). The job's value is the answer;
   what went wrong is thrown, in words, with the code (the way a refused QR write is said - AccessDomGap).
*/
ErrorCode KESScriptProvider::Trial(IScriptRequestData* data, IScript* script)
{
	ScriptData job;
	ErrorCode result = data->ExtractRequestData(p_KESJob, job);
	if (result != kSuccess)
	{
		Utils<IScriptErrorUtils> scriptErrorUtils;
		return scriptErrorUtils.Exists() ? scriptErrorUtils->SetMissingRequiredParameterErrorData(data, p_KESJob) : result;
	}
	ScriptData value;
	std::string why;
	result = KESTrial::RunForScript(data, job, value, why);
	if (result != kSuccess)
		return Throw(result, why.empty() ? std::string("the trial failed") : why);
	data->AppendReturnData(script, e_KESTrial, value);
	return kSuccess;
}


/* DoPython
   app.kesDoPython(script[, withArguments][, undoMode][, undoName]) - a Python script run from a script of another
   language (KESPythonLang::RunForScript): app.doScript's own arguments but the language. The script's value is the
   answer; what went wrong is thrown, in words, with the code (the way a trial that failed is said - Trial).
*/
ErrorCode KESScriptProvider::DoPython(IScriptRequestData* data, IScript* script)
{
	ScriptData what;
	ErrorCode result = data->ExtractRequestData(p_KESDoPythonScript, what);
	if (result != kSuccess)
	{
		Utils<IScriptErrorUtils> scriptErrorUtils;
		return scriptErrorUtils.Exists() ? scriptErrorUtils->SetMissingRequiredParameterErrorData(data, p_KESDoPythonScript) : result;
	}
	ScriptData arguments, mode, name;
	const bool handed = data->ExtractRequestData(p_WithArguments, arguments) == kSuccess && !arguments.IsEmpty();
	unsigned long undoMode = en_UndoScriptRequest;
	ScriptID asked;
	if (data->ExtractRequestData(p_UndoMode, mode) == kSuccess && !mode.IsEmpty() && mode.GetEnumeration(&asked) == kSuccess)
		undoMode = asked.Get();
	PMString undoName;
	if (data->ExtractRequestData(p_UndoName, name) == kSuccess && !name.IsEmpty())
		(void)name.GetPMString(undoName);
	undoName.SetTranslatable(kFalse);
	ScriptData value;
	bool hasValue = false;
	std::string why;
	result = static_cast<ErrorCode>(KESPythonLang::RunForScript(data, what, handed ? &arguments : nullptr, undoMode, undoName.GetUTF8String(), value, hasValue, why));
	if (result != kSuccess)
		return Throw(result, why.empty() ? std::string("the Python script failed") : why);
	data->AppendReturnData(script, e_KESDoPython, hasValue ? value : ScriptData());
	return kSuccess;
}




/* ClearRuby
   text.kesClearRuby() - the thirty ruby attributes off this text object's range (KESRubyText::Clear - the
   ruby tool's own clearing, ClearOverridesCmd). The object's text and range are the official pair basicme reads
   (BscMEScriptProvider.cpp: ITextScriptUtils::QueryTextModel / GetScriptTextRange). Success and refusal both come
   back as the text, as app.kesTaskStart's do.
*/
ErrorCode KESScriptProvider::ClearRuby(IScriptRequestData* data, IScript* script)
{
	std::string out;
	Utils<ITextScriptUtils> textScripts;
	InterfacePtr<ITextModel> model(textScripts.Exists() ? textScripts->QueryTextModel(script) : nil);
	if (model == nil)
		out = "nothing cleared: this object is not text (call it on text - app.selection[0] when text is selected, or a character, word, line or paragraph)";
	else
	{
		const RangeData range = textScripts->GetScriptTextRange(script);
		const TextIndex at = range.Start(nil);
		const int32 len = range.Length();
		if (len <= 0)
			out = "nothing cleared: the range is empty (an insertion point)";
		else if (KESRubyText::Clear(model, at, len) != kSuccess)
			out = "not cleared: InDesign refused to remove the ruby attributes (nothing was changed)";
		else
		{
			std::ostringstream o;
			o << "cleared every ruby attribute from " << len << " character(s)";
			out = o.str();
		}
	}

	PMString text;
	text.SetUTF8String(out);
	text.SetTranslatable(kFalse);
	ScriptData outputData;
	outputData.SetWideString(WideString(text));
	data->AppendReturnData(script, e_KESClearRuby, outputData);
	return kSuccess;
}


/* InsertGlyph
   text.kesInsertGlyph(glyph) - the official snippet's OPTION 5 (SnpInsertGlyph.cpp), the last resort it falls to for a glyph with
   no character of its own, as the Glyphs panel puts one in: the place holder put in - kTextChar_SpecialGlyph (U+FFFD) for a Roman
   font, kTextChar_NonRomanSpecialGlyph (U+001A) for another - the OpenType feature list cleared on it ("so that the composer doesn't
   get confused", the snippet's words) and kTextAttrSpecialGlyphBoss applied, naming the glyph by its ID and, when the font has
   names, by its name. One command sequence, so one undo step; a command that fails rolls all of it back.
   WHY A METHOD (2026-11-02, another plug-in's M9 round): changeGlyph cannot make such a glyph - Minion Pro's glyph 277 came in as the
    character fi and the rest were refused as an invalid glyph substitution - and a bare U+FFFD put in through the DOM is dropped.
    another plug-in's test material for special glyphs was written in C++.
*/
ErrorCode KESScriptProvider::InsertGlyph(IScriptRequestData* data, IScript* script)
{
	std::string out;
	ErrorCode refused = kSuccess;		// the code a refusal is thrown under, in `out`'s words
	do
	{
		ScriptData argument;
		int32 glyph = -1;
		if (data->ExtractRequestData(p_KESGlyphID, argument) != kSuccess || argument.GetInt32(&glyph) != kSuccess || glyph < 0)
		{
			out = "nothing put in: give the glyph's ID, a whole number from 0";
			refused = kInvalidParameterError;
			break;
		}
		Utils<ITextScriptUtils> textScripts;
		InterfacePtr<ITextModel> model(textScripts.Exists() ? textScripts->QueryTextModel(script) : nil);
		if (model == nil)
		{
			out = "nothing put in: this object is not text (an insertion point, a character, a word, a paragraph ...)";
			refused = kInvalidParameterError;
			break;
		}
		// LOCKED TEXT IS REFUSED (2026-11-07): the glyph's insert went through story.kesLocked (measured).
		if (KESStoryLock::Held(::GetUIDRef(model)))
		{
			out = std::string("nothing put in: ") + KESStoryLock::HeldWords();
			refused = kObjectIsLockedError;
			break;
		}
		const RangeData range = textScripts->GetScriptTextRange(script);
		const TextIndex at = range.Start(nil);

		// The font the composer draws with there - the one the glyph ID is of.
		InterfacePtr<IPMFont> font;
		{
			InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
			IDrawingStyle* style = nil;
			if (scanner != nil)
			{
				TextIterator place = scanner->QueryDataAt(at, &style, nil);
				if (style != nil)
				{
					font.reset(style->QueryFont());
					style->Release();		// QueryDataAt hands it AddRef'd (SnpInsertGlyph.cpp)
				}
			}
		}
		if (font == nil)
		{
			out = "nothing put in: the font applied there could not be read";
			refused = kFailure;
			break;
		}
		PMString fontName;
		fontName.SetTranslatable(kFalse);
		font->AppendFontName(fontName);
		const int32 glyphs = font->GetNumGlyphs();
		if (glyph >= glyphs)
		{
			std::ostringstream o;
			o << "nothing put in: " << fontName.GetUTF8String() << " has glyphs 0 to " << (glyphs - 1) << ", and " << glyph << " is past them";
			out = o.str();
			refused = kInvalidParameterError;
			break;
		}
		// A COMPOSITE FONT'S GLYPH IS ONE OF AN ENTRY'S FONT (measured 2026-12-12): a composite font numbers a glyph by the
		//  entry that draws it - the entry's index (0 the kanji) times 65536, plus the glyph's ID in that entry's font - and its
		//  GetNumGlyphs() is the last entry's end, so a number between two entries' glyphs passed the check above. A glyph put
		//  in by such a number is drawn by that entry's font (34 by the kanji font, 4 x 65536 + 34 by the roman one - the
		//  widths in the composed line said so). Asked where the entry's font is on this computer.
		KESCharacterGlyph::ComponentGlyph component;
		if (KESCharacterGlyph::ComponentOf(::GetDataBase(model), font, glyph, component, true)
			&& component.glyphs >= 0 && component.glyph >= component.glyphs)
		{
			std::string entryFont = component.font.GetUTF8String();
			std::replace(entryFont.begin(), entryFont.end(), '\t', ' ');
			std::ostringstream o;
			o << "nothing put in: " << fontName.GetUTF8String() << " is a composite font - a glyph of it is its entry's index x 65536 + the glyph's ID "
			  << "in that entry's font. Entry " << component.setting << " draws with " << entryFont << ", which has glyphs 0 to "
			  << (component.glyphs - 1) << ", and " << component.glyph;
			if (component.glyph != glyph)
				o << " (of " << glyph << ")";
			o << " is past them";
			out = o.str();
			refused = kInvalidParameterError;
			break;
		}

		const bool roman = (font->GetWritingScript() == 0);
		boost::shared_ptr<WideString> holder(new WideString);
		holder->Append(UTF32TextChar(roman ? kTextChar_SpecialGlyph : kTextChar_NonRomanSpecialGlyph));

		InterfacePtr<ITextAttrSpecialGlyph> attr(::CreateObject2<ITextAttrSpecialGlyph>(kTextAttrSpecialGlyphBoss));
		if (attr == nil)
		{
			out = "nothing put in: the special glyph attribute could not be made";
			refused = kFailure;
			break;
		}
		attr->Set(nil);
		attr->SetGlyphID(static_cast<Text::GlyphID>(glyph));
		// A NAME ONLY WHERE THE FONT HAS ONE FOR THIS GLYPH. IPMFont::GetGlyphName reads the name it is handed without looking
		//  whether one came - it killed InDesign 21.0.2 on a font with no glyph names (2026-11-10). A CID-keyed font has none
		//  (Kozuka Mincho and Gothic Pr6N: 0 names of 23,060 glyphs), nor has a composite font; the ten fonts with names
		//  measured 2026-12-12 had as many as glyphs. The snippet asks GetNumGlyphNames() > 0; this asks for the glyph itself.
		std::string glyphName;
		if (glyph < font->GetNumGlyphNames())
		{
			glyphName = font->GetGlyphName(static_cast<Text::GlyphID>(glyph));
			if (!glyphName.empty())
				attr->Set(glyphName.c_str());
		}

		ErrorCode status = kFailure;
		const int32 kNotRead = -2;
		int32 readBack = kNotRead;		// the glyph the character holds after the commands, when they all succeeded
		{
			CmdUtils::SequencePtr sequence;
			PMString stepName("Insert Glyph");
			stepName.SetTranslatable(kFalse);
			sequence->SetName(stepName);
			InterfacePtr<ITextModelCmds> modelCmds(model, UseDefaultIID());
			InterfacePtr<ICommand> insertCmd(modelCmds != nil ? modelCmds->InsertCmd(at, holder) : nil);
			status = (insertCmd != nil) ? CmdUtils::ProcessCommand(insertCmd) : kFailure;
			if (status == kSuccess)
			{
				InterfacePtr<ICommand> clearCmd(Utils<ITextAttrUtils>()->BuildClearTextAttrCmd(model, at, 1, kTextAttrOTFeatureListBoss,
																							   kCharAttrStrandBoss));
				status = (clearCmd != nil) ? CmdUtils::ProcessCommand(clearCmd) : kFailure;
			}
			if (status == kSuccess)
			{
				InterfacePtr<ICommand> attrCmd(Utils<ITextAttrUtils>()->BuildApplyTextAttrCmd(model, at, 1, attr, kCharAttrStrandBoss));
				// MISSING GLYPH PROTECTION OFF FOR THIS ONE COMMAND (2026-11-02): the apply carries IFontLockingData at
				//  kAllowFontLockingWithOverride, and with Preferences' "protect when changing fonts" on (the default) it judged the
				//  placeholder - a U+001A, no glyph of its own in a Japanese font - missing: it put up the alert that missing glyph
				//  protection is on, left the glyph at 0 and still returned kSuccess (measured with a probe:
				//  Kozuka Mincho glyph 100 went in at kTurnOffFontLocking, no alert; U+FFFD in Minion Pro was
				//  never stopped). The glyph is one the font has - checked above - so this is the per-command form of the Ctrl+Alt
				//  override the alert offers a person. The person's preferences are not touched.
				InterfacePtr<IFontLockingData> locking(attrCmd, UseDefaultIID());
				if (locking != nil)
					locking->SetFontLockingLevel(IFontLockingData::kTurnOffFontLocking);
				status = (attrCmd != nil) ? CmdUtils::ProcessCommand(attrCmd) : kFailure;
			}
			// WHAT IS THERE, NOT WHAT THE COMMANDS SAID: a refusal that returns kSuccess answered "put in" over a glyph 0 once. The
			//  character is read back, and anything but the glyph asked for rolls the whole of it back.
			if (status == kSuccess)
			{
				InterfacePtr<IComposeScanner> scanner(model, UseDefaultIID());
				InterfacePtr<const IAttrReport> report(scanner != nil ? scanner->QueryAttributeAt(at, at + 1, kTextAttrSpecialGlyphBoss) : nil);
				InterfacePtr<const ITextAttrSpecialGlyph> placed(report, UseDefaultIID());
				readBack = (placed != nil) ? static_cast<int32>(placed->GetGlyphID()) : -1;
				if (readBack != glyph)
					status = kFailure;
			}
			// A failure the commands did not set as the global error would let the sequence commit half of it: set, so it rolls back.
			if (status != kSuccess && ErrorUtils::PMGetGlobalErrorCode() == kSuccess)
				ErrorUtils::PMSetGlobalErrorCode(status);
		}
		if (status != kSuccess)
		{
			ErrorUtils::PMSetGlobalErrorCode(kSuccess);		// rolled back; the script hears it as the answer
			refused = kFailure;
			if (readBack != kNotRead)
			{
				std::ostringstream o;
				o << "nothing put in: the commands ran, but the character held ";
				if (readBack >= 0)
					o << "glyph " << readBack;
				else
					o << "no special glyph";
				o << " after them, not glyph " << glyph << " - InDesign kept it from taking, and all of it was rolled back";
				out = o.str();
			}
			else
				out = "nothing put in: InDesign refused the commands, and what they began was rolled back";
			break;
		}
		std::ostringstream o;
		o << "put in glyph " << glyph << (glyphName.empty() ? std::string() : " (" + glyphName + ")") << " of " << fontName.GetUTF8String()
		  << " at index " << at << " - a " << (roman ? "U+FFFD" : "U+001A") << " that draws it; one undo step, \"Insert Glyph\"";
		out = o.str();
	} while (false);

	// NOTHING PUT IN IS THROWN (2026-11-03, the DOM dogfood): a glyph ID past the font's last came back as the value "nothing put
	//  in: ...", and a script putting glyphs in a loop went on as if it had been - kmcpMark, kesTrial and the QR setters refuse
	//  by throwing, and that is how a script hears a refusal. What was put in is still the answer.
	if (refused != kSuccess)
		return Throw(refused, out);

	PMString text;
	text.SetUTF8String(out);
	text.SetTranslatable(kFalse);
	ScriptData outputData;
	outputData.SetWideString(WideString(text));
	data->AppendReturnData(script, e_KESInsertGlyph, outputData);
	return kSuccess;
}


/* AccessRuby
   character.kesRubyOn / character.kesRubyBase - READ ONLY. The character's place is its own range's start
   (ITextScriptUtils, as ClearRuby reads it); the answer is KESRubyText::At's - a ruby a reader would see, not
   rubyFlag (which InDesign sets on a footnote marker by itself).
*/
ErrorCode KESScriptProvider::AccessRuby(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	if (data->IsPropertyPut())
		return RefuseWrite(data, propID);
	if (!data->IsPropertyGet())
		return CScriptProvider::AccessProperty(propID, data, script);

	bool visible = false;
	std::string base;
	Utils<ITextScriptUtils> textScripts;
	InterfacePtr<ITextModel> model(textScripts.Exists() ? textScripts->QueryTextModel(script) : nil);
	if (model != nil)
	{
		const RangeData range = textScripts->GetScriptTextRange(script);
		visible = KESRubyText::At(model, range.Start(nil), base);
	}

	ScriptData outputData;
	if (propID.Get() == p_KESRubyOn)
		outputData.SetBoolean(visible ? kTrue : kFalse);
	else
	{
		PMString text;
		text.SetUTF8String(visible ? base : std::string());
		text.SetTranslatable(kFalse);
		outputData.SetWideString(WideString(text));
	}
	data->AppendReturnData(script, propID, outputData);
	return kSuccess;
}


/* AccessTableWhere
   cell.kesParentPage / kesParentTextFrame, and the same on a row - READ ONLY (KESTableWhere.h says how it is found).
   Nowhere is null, as InDesign's own parentPage answers for an item on the pasteboard - the shape basicshape returns its
   parentStory in (BscShpScriptProvider.cpp, AccessParentStory: ScriptData of a nil IScript).
*/
ErrorCode KESScriptProvider::AccessTableWhere(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	if (data->IsPropertyPut())
		return RefuseWrite(data, propID);
	if (!data->IsPropertyGet())
		return CScriptProvider::AccessProperty(propID, data, script);

	UIDRef frame, page;
	KESTableWhere::Locate(script, frame, page);
	const UIDRef& which = (propID.Get() == p_KESParentPage) ? page : frame;
	if (which.GetDataBase() != nil && which.GetUID() != kInvalidUID)
	{
		InterfacePtr<IScript> answer(which, UseDefaultIID());
		data->AppendReturnData(script, propID, ScriptData(answer));
	}
	else
		data->AppendReturnData(script, propID, ScriptData((IScript*) nil));
	return kSuccess;
}


/* AccessDomGap
   Read; written only where named below (a QR code's, a view's, the Book panel's and a panel's column), the rest refused as
   AccessRuby refuses; a property KESDomGaps does not answer goes to the base class.
*/
ErrorCode KESScriptProvider::AccessDomGap(ScriptID propID, IScriptRequestData* data, IScript* script)
{
	// A QR CODE'S CONTENTS AND COLOUR ARE WRITTEN TOO (2026-11-02 - hard to get wrong): made again in its frame
	//  with the same kind (KESDomGaps::PutQR). A value it cannot take is refused as an invalid value of that property - the
	//  standard message; what it takes is in the property's help text.
	// AND WHERE A LAYOUT WINDOW'S VIEW LOOKS (2026-11-03, layoutWindow.kesViewCenter / kesViewOrigin - KESDomGaps::PutView).
	// AND THE BOOK PANEL'S FRONT TAB AND CHAPTERS, A PANEL'S COLUMN IN ICONS (2026-11-10 - KESDomGaps::PutPanels).
	// AND A PANEL'S CLOSE BOX AND ITS BOX ON SCREEN (2026-12-08 - the same).
	const bool viewPut = (propID.Get() == p_KESViewCenter || propID.Get() == p_KESViewOrigin);
	const bool panelPut = (propID.Get() == p_KESFrontBook || propID.Get() == p_KESSelectedBookContents || propID.Get() == p_KESIconic
						   || propID.Get() == p_KESClosed || propID.Get() == p_KESScreenBounds);
	if (data->IsPropertyPut() && (propID.Get() == p_KESQRCodeContents || propID.Get() == p_KESQRCodeColor || viewPut || panelPut))
	{
		ScriptData value;
		ErrorCode result = data->ExtractRequestData(propID, value);
		if (result != kSuccess)
			return result;
		std::string why;
		result = viewPut ? KESDomGaps::PutView(propID, value, script, why)
			   : panelPut ? KESDomGaps::PutPanels(propID, value, data, script, why)
						  : KESDomGaps::PutQR(propID, value, script, why);
		// THE REASON IN WORDS (2026-11-02, measured): IScriptErrorUtils' invalid-value message named the value - "expected
		//  Swatch or String, received 'Black'" for a frame with no QR code, "expected Array of Strings" for one string too
		//  many - which sends a reader to the wrong place. The global error with its string is thrown instead.
		return Thrown(result, why);
	}
	if (data->IsPropertyPut())
		return RefuseWrite(data, propID);
	ScriptData out;
	if (!data->IsPropertyGet() || !KESDomGaps::Get(propID, script, out, data))
		return CScriptProvider::AccessProperty(propID, data, script);
	data->AppendReturnData(script, propID, out);
	return kSuccess;
}


/* AddContent
   The answer is a sentence, as kesInsertGlyph's is: what was added and what the assignment holds then, or why nothing was.
*/
ErrorCode KESScriptProvider::AddContent(IScriptRequestData* data, IScript* script)
{
	std::string said;
	const ErrorCode result = KESDomGaps::AddContent(data, script, said);
	PMString text;
	text.SetUTF8String(said);
	text.SetTranslatable(kFalse);
	ScriptData out;
	out.SetWideString(WideString(text));
	data->AppendReturnData(script, e_KESAddContent, out);
	return result;
}


// End, KESScriptProvider.cpp.
