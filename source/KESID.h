//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (KES): the model half's IDs.
//
//  Numbers: this half's classes, interfaces, messages and implementations are kKESPrefix + 0 to + 127 (KESDoorID.h).
//
//  THE SCRIPT ELEMENTS KEEP THE NUMBERS THEY WERE BORN WITH, in the two bands of Kohaku MCP for Adobe InDesign, which this code
//  was part of: there are more of them than the band here holds. Nothing new goes into those two bands from this side: a new
//  element takes kKESPrefix + n, and the retired numbers there stay retired.
//
//========================================================================================

#ifndef __KESID_h__
#define __KESID_h__

#include "SDKDef.h"
#include "KESBoundaryID.h"	// the product's name, version and PluginIDs - shared with the UI half

// ClassIDs:
/** Starts and retires what this half runs, on the main thread only: a startup/shutdown service in
	a MODEL plug-in is called on the startup and shutdown of EVERY background thread unless it says
	otherwise, and the saying-otherwise is kCMainThreadStartupShutdownProviderImpl, in the resource,
	not a guard inside Shutdown().
*/
DECLARE_PMID(kClassIDSpace, kKESStartupShutdownBoss, kKESPrefix + 0)
/** Serves what this half publishes to scripting, through the Provider blocks of KES.fr that name it (Caption Setup and a font's
	measures have providers of their own). Its parent must be kBaseScriptProviderBoss, whose machinery hands it the work - KES.fr.
*/
DECLARE_PMID(kClassIDSpace, kKESScriptProviderBoss, kKESPrefix + 1)
/** The command watcher (KESCmdWatch.h). Holds Adobe's IID_ICOMMANDINTERCEPTOR and nothing of
    our own, because the command processor asks for that interface by name and never for a boss.
*/
DECLARE_PMID(kClassIDSpace, kKESCmdWatchBoss, kKESPrefix + 2)
/** The document/lifecycle watcher (KESDocWatch.h). Holds Adobe's IID_IK2SERVICEPROVIDER and
    IID_IRESPONDER, the pair every signal responder needs - the provider names which signals this
    boss answers, the responder answers them.
    WHY A SECOND WATCHER AT ALL, next to kKESCmdWatchBoss. A command interceptor is handed
    commands, and a document being created is not reported as one: measured, a single
    documents.add() ran 351 commands, all of them building the CONTENTS, none of them naming the
    document that had just come into being. An interceptor runs BEFORE each command, so it cannot
    name what that command is about to create. Signals fire after the fact and carry the document.
*/
DECLARE_PMID(kClassIDSpace, kKESDocWatchBoss, kKESPrefix + 3)
// RETIRED: kKESPrefix + 4 - the task-start store (until 2026-12-25). Not to be used again.
/** A pin's text focus (text.kesPin - KESTextFocus.cpp): kTextFocusBoss with IID_ITEXTFOCUS replaced, so the person's Undo and
	Redo put it back. Never persisted: a focus lives in memory only. */
DECLARE_PMID(kClassIDSpace, kKESTextFocusBoss, kKESPrefix + 5)
/** A kept copy's store (app.kesKeep - KESKeep.cpp): a data exchange controller of our own whose scrap database holds one copy,
	one store a copy. Created by name with CreateObject2, never registered with the clipboard or a drag. */
DECLARE_PMID(kClassIDSpace, kKESKeepStoreBoss, kKESPrefix + 6)
/** Caption Setup in the DOM (KESCaptionPrefs.cpp): the preferences object's provider, the lines' provider, and a line's proxy object. */
DECLARE_PMID(kClassIDSpace, kKESCaptionPrefsProviderBoss, kKESPrefix + 7)
DECLARE_PMID(kClassIDSpace, kKESCaptionLinesProviderBoss, kKESPrefix + 8)
DECLARE_PMID(kClassIDSpace, kKESCaptionLineScriptBoss, kKESPrefix + 9)
DECLARE_PMID(kClassIDSpace, kKESSetCaptionPrefsCmdBoss, kKESPrefix + 10)
DECLARE_PMID(kClassIDSpace, kKESFontMetricsProviderBoss, kKESPrefix + 11)
// The text edits seen as they are made (KESTextEvents.cpp) - a post-process service of the text commands.
DECLARE_PMID(kClassIDSpace, kKESTextEditRecorderBoss, kKESPrefix + 12)
// A date text variable's Japanese era calendar set in a command of this plug-in's own (dateVariablePreference.kesEmperorDate):
// InDesign's own change command takes a ChangeVariableInfo, whose definition is not in the SDK.
DECLARE_PMID(kClassIDSpace, kKESSetEmperorDateCmdBoss, kKESPrefix + 13)
// A placed Photoshop file's applied layer comp recorded in a command of this plug-in's own (image.kesLayerComp -
// KESLayerComps.cpp): InDesign's kChangeVisibleLayersCmdBoss shows a comp's layers but does not record which comp it is.
DECLARE_PMID(kClassIDSpace, kKESSetLayerCompCmdBoss, kKESPrefix + 14)
// A text on a path's brackets set (KESFormulaPath.cpp): the SDK has IMainItemTOPData::SetAbscissae and no command
// that calls it - a path that grows (pageItem.kesDrawPart) takes its text along through this one.
DECLARE_PMID(kClassIDSpace, kKESSetPathTextEndsCmdBoss, kKESPrefix + 15)
// (+ 16 is kKESPythonMgrBoss - KESDoorID.h)
// A function of a Python script's, as InDesign holds one (KESPythonLang.cpp): an event's listener is called back
// through it - each of InDesign's own languages has such a boss.
DECLARE_PMID(kClassIDSpace, kKESPythonFunctorBoss, kKESPrefix + 17)
// A kesOnCommand job as InDesign holds its listener's function (KESCommandEvents.cpp): a functor of this plug-in's
// own whose context is the Python language's engine, so InDesign calls this plug-in's runner, which calls the person's function
// only for the commands the job named.
DECLARE_PMID(kClassIDSpace, kKESCommandJobBoss, kKESPrefix + 18)
// The recent actions' model half: the watch's kept state and the last style a person applied, for the UI half -
// IKESRepeatControl.h.
DECLARE_PMID(kClassIDSpace, kKESRepeatControlBoss, kKESPrefix + 19)
// The click events: the UI half's door to kesAfterDoubleClick / kesAfterMiddleClick - IKESClickControl.h.
DECLARE_PMID(kClassIDSpace, kKESClickControlBoss, kKESPrefix + 20)
// What InDesign skipped reading an IDML or a snippet: the INX manager's error handler - KESImportProblems.cpp.
DECLARE_PMID(kClassIDSpace, kKESINXErrorHandlerBoss, kKESPrefix + 21)
/** Which objects of a database were written since a moment (KESTouched.h): one a watch. */
DECLARE_PMID(kClassIDSpace, kKESTouchedBoss, kKESPrefix + 22)
/** XSLT 2.0 and 3.0 in InDesign's own XML import: its transformer - KESXsltImport.cpp. */
DECLARE_PMID(kClassIDSpace, kKESXsltImportBoss, kKESPrefix + 23)
/** A DTD in many files in InDesign's own XML import - KESXmlEntities.cpp: what gives the import its document, and what is
	asked for each file that names. */
DECLARE_PMID(kClassIDSpace, kKESXmlAcquirerBoss, kKESPrefix + 24)
DECLARE_PMID(kClassIDSpace, kKESXmlEntityResolverBoss, kKESPrefix + 25)
// next free ClassID: kKESPrefix + 26 (to + 127)

// InterfaceIDs:
// (+ 0 was IID_IKESUIREADER before 2026-12-28, now + 9 - KESDoorID.h)
// The lazy observer on a document's subject that tells kesAfterTextChange (KESTextEvents.cpp) - an IID of our own: kDocBoss
// carries other people's IID_IOBSERVER.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESTEXTEVENTSOBSERVER, kKESPrefix + 1)
// (+ 2 is IID_IKESLOGREADER - KESDoorID.h)
// The command event (KESCommandEvents.cpp): a regular observer on the document's subject under IID_ICOMMANDMGR,
// where the CommandMgr tells each command's Before and After Do.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESCOMMANDEVENTSOBSERVER, kKESPrefix + 3)
// ... and its undo and redo: a regular observer on kSessionBoss, on the command processor's subject under
// IID_ICMDHISTORY from the first document to shutdown (kesAfterTextChange asks it too).
DECLARE_PMID(kInterfaceIDSpace, IID_IKESHISTORYOBSERVER, kKESPrefix + 4)
// The recent actions: the interface the UI half asks - and the PROTOCOL of kKESRepeatChangedMessage on the session, the same id
// in two roles. IKESRepeatControl.h.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESREPEATCONTROL, kKESPrefix + 5)
// The click events - IKESClickControl.h.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESCLICKCONTROL, kKESPrefix + 6)
// What kKESTouchedBoss is asked for by: Adobe's IDatabaseObserver, which has no IID of its own.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESTOUCHED, kKESPrefix + 7)
// (+ 8 is IID_IKESXSLTEXPORT - KESDoorID.h)
// next free InterfaceID: kKESPrefix + 10 (to + 127)

// MessageIDs:
// "A person applied a style the recent actions recorded" - no payload; the UI half asks IKESRepeatControl.
DECLARE_PMID(kMessageIDSpace, kKESRepeatChangedMessage, kKESPrefix + 0)
// "A document is closing" (its kBeforeCloseDoc) - changedBy is its IDataBase*, an address the UI half compares and never
// follows: the styles recorded of that document go at once, before the address can be the next document's.
DECLARE_PMID(kMessageIDSpace, kKESRepeatClosingMessage, kKESPrefix + 1)
// "A person cleared the text's overrides with a command of no action" (a style panel's Clear Overrides button) - no payload; the
// UI half asks IKESRepeatControl::LastClearStrand.
DECLARE_PMID(kMessageIDSpace, kKESRepeatClearedMessage, kKESPrefix + 2)
// next free MessageID: kKESPrefix + 3 (to + 127)

// ImplementationIDs:
DECLARE_PMID(kImplementationIDSpace, kKESStartupShutdownImpl, kKESPrefix + 0)
DECLARE_PMID(kImplementationIDSpace, kKESScriptProviderImpl, kKESPrefix + 1)
DECLARE_PMID(kImplementationIDSpace, kKESCmdWatchImpl, kKESPrefix + 2)
DECLARE_PMID(kImplementationIDSpace, kKESDocWatchServiceProviderImpl, kKESPrefix + 3)
DECLARE_PMID(kImplementationIDSpace, kKESDocWatchResponderImpl, kKESPrefix + 4)
// RETIRED: kKESPrefix + 5 - the task-start store's controller (until 2026-12-25). Not to be used again.
// A pin's IID_ITEXTFOCUS (KESTextFocus.cpp) - a CViewInterface, CREATE_VIEW_PMINTERFACE.
DECLARE_PMID(kImplementationIDSpace, kKESTextFocusImpl, kKESPrefix + 6)
// A kept copy's store: its controller (KESKeep.cpp).
DECLARE_PMID(kImplementationIDSpace, kKESKeepStoreImpl, kKESPrefix + 7)
// Caption Setup in the DOM (KESCaptionPrefs.cpp).
DECLARE_PMID(kImplementationIDSpace, kKESCaptionPrefsProviderImpl, kKESPrefix + 8)
DECLARE_PMID(kImplementationIDSpace, kKESCaptionLinesProviderImpl, kKESPrefix + 9)
DECLARE_PMID(kImplementationIDSpace, kKESCaptionLineScriptImpl, kKESPrefix + 10)
DECLARE_PMID(kImplementationIDSpace, kKESSetCaptionPrefsCmdImpl, kKESPrefix + 11)
DECLARE_PMID(kImplementationIDSpace, kKESFontMetricsProviderImpl, kKESPrefix + 12)
// kesAfterTextChange (KESTextEvents.cpp): the document's observer and the edits' recorder.
DECLARE_PMID(kImplementationIDSpace, kKESTextEventsObserverImpl, kKESPrefix + 13)
DECLARE_PMID(kImplementationIDSpace, kKESTextEditRecorderImpl, kKESPrefix + 14)
DECLARE_PMID(kImplementationIDSpace, kKESSetEmperorDateCmdImpl, kKESPrefix + 15)
// The command log's reader (KESLogReader.cpp).
DECLARE_PMID(kImplementationIDSpace, kKESLogReaderImpl, kKESPrefix + 16)
// A placed Photoshop file's applied layer comp (KESLayerComps.cpp).
DECLARE_PMID(kImplementationIDSpace, kKESSetLayerCompCmdImpl, kKESPrefix + 17)
// The command event's observer (KESCommandEvents.cpp).
DECLARE_PMID(kImplementationIDSpace, kKESCommandEventsObserverImpl, kKESPrefix + 18)
// A text on a path's brackets set (KESFormulaPath.cpp).
DECLARE_PMID(kImplementationIDSpace, kKESSetPathTextEndsCmdImpl, kKESPrefix + 19)
// Python as a scripting language (KESPythonLang.cpp) - IScriptManager, IScriptEngine, IScriptRunner.
DECLARE_PMID(kImplementationIDSpace, kKESPythonManagerImpl, kKESPrefix + 20)
DECLARE_PMID(kImplementationIDSpace, kKESPythonEngineImpl, kKESPrefix + 21)
DECLARE_PMID(kImplementationIDSpace, kKESPythonRunnerImpl, kKESPrefix + 22)
// A function of a Python script's (KESPythonLang.cpp) - IScriptCoreFunctor.
DECLARE_PMID(kImplementationIDSpace, kKESPythonFunctorImpl, kKESPrefix + 23)
// A kesOnCommand job's functor (KESCommandEvents.cpp) - IScriptCoreFunctor.
DECLARE_PMID(kImplementationIDSpace, kKESCommandJobFunctorImpl, kKESPrefix + 24)
// The command event's undo and redo (KESCommandEvents.cpp) - the observer of the command processor's subject.
DECLARE_PMID(kImplementationIDSpace, kKESHistoryObserverImpl, kKESPrefix + 25)
// The recent actions' model half - IKESRepeatControl.
DECLARE_PMID(kImplementationIDSpace, kKESRepeatControlImpl, kKESPrefix + 26)
// The click events - IKESClickControl, KESClickEvents.cpp.
DECLARE_PMID(kImplementationIDSpace, kKESClickControlImpl, kKESPrefix + 27)
// What InDesign skipped reading an IDML or a snippet - IINXErrorHandler, KESImportProblems.cpp.
DECLARE_PMID(kImplementationIDSpace, kKESINXErrorHandlerImpl, kKESPrefix + 28)
// Which objects were written since a moment - an IDatabaseObserver, KESTouched.cpp.
DECLARE_PMID(kImplementationIDSpace, kKESTouchedImpl, kKESPrefix + 29)
// XSLT 2.0 and 3.0 in InDesign's own XML import - KESXsltImport.cpp.
DECLARE_PMID(kImplementationIDSpace, kKESXsltTransformerImpl, kKESPrefix + 30)
DECLARE_PMID(kImplementationIDSpace, kKESXsltImportPrefsImpl, kKESPrefix + 31)
// A DTD in many files in InDesign's own XML import - KESXmlEntities.cpp.
DECLARE_PMID(kImplementationIDSpace, kKESXmlAcquirerImpl, kKESPrefix + 32)
DECLARE_PMID(kImplementationIDSpace, kKESXmlEntityResolverImpl, kKESPrefix + 33)
// XSLT 2.0 and 3.0 on InDesign's own XML export - KESXsltExport.cpp.
DECLARE_PMID(kImplementationIDSpace, kKESXsltExportImpl, kKESPrefix + 34)
// next free ImplementationID: kKESPrefix + 35 (to + 127)

/** The icon a .py has in the Scripts panel (KES.fr; the runner's GetFileIcon): PNGA / PNGAD at 16, +kHIDPIIconOffset
	at 32, +kHIDPIIconOffset150 at 24, and SVGA / SVGAD. The only picture this half of the plug-in carries. */
#define kKESPythonFileIconRsrcID	1040

// ScriptInfoIDs:
// The bands the elements above were born in. The MCP side has numbers of its own in both (KIDMCPID.h) and goes on in the second
// from + 39: the last one of this side there is + 38, and nothing is added to either from here.
#define kKESOldBand1Prefix	RezLong(0x1EA800)
#define kKESOldBand2Prefix	RezLong(0x1EB700)
DECLARE_PMID(kScriptInfoIDSpace, kKESShortBleedsMethodScriptElement, kKESPrefix + 0)	// document.kesShortBleeds() (KESShortBleed)
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskLooksMethodScriptElement, kKESPrefix + 1)		// document.kesTaskLooks() (KESTaskCompareDom)
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskStoriesMethodScriptElement, kKESPrefix + 2)	// document.kesTaskStories()
DECLARE_PMID(kScriptInfoIDSpace, kKESCheckReferencesMethodScriptElement, kKESPrefix + 3)		// book / document.kesCheckReferences() (KESCheckReferences)
DECLARE_PMID(kScriptInfoIDSpace, kKESUpdateReferencesMethodScriptElement, kKESPrefix + 4)	// book / document.kesUpdateReferences()
DECLARE_PMID(kScriptInfoIDSpace, kKESBendAlongMethodScriptElement, kKESPrefix + 5)		// pageItem.kesBendAlong (KESBend)
DECLARE_PMID(kScriptInfoIDSpace, kKESBendAgainMethodScriptElement, kKESPrefix + 6)		// pageItem.kesBendAgain
DECLARE_PMID(kScriptInfoIDSpace, kKESUnbendMethodScriptElement, kKESPrefix + 7)		// pageItem.kesUnbend
DECLARE_PMID(kScriptInfoIDSpace, kKESBendAllAgainMethodScriptElement, kKESPrefix + 8)		// document.kesBendAllAgain
DECLARE_PMID(kScriptInfoIDSpace, kKESBentPropertyScriptElement, kKESPrefix + 9)		// pageItem.kesBent
DECLARE_PMID(kScriptInfoIDSpace, kKESXSLTMethodScriptElement, kKESPrefix + 10)			// app.kesXSLT() (KESXsltDom)
DECLARE_PMID(kScriptInfoIDSpace, kKESXQueryMethodScriptElement, kKESPrefix + 11)			// app.kesXQuery()
DECLARE_PMID(kScriptInfoIDSpace, kKESXSLTMessagesPropertyScriptElement, kKESPrefix + 12)	// app.kesXSLTMessages
DECLARE_PMID(kScriptInfoIDSpace, kKESValidateXMLMethodScriptElement, kKESPrefix + 13)		// app.kesValidateXML() (KESXmlCheck)
DECLARE_PMID(kScriptInfoIDSpace, kKESCompareXMLMethodScriptElement, kKESPrefix + 14)		// document.kesCompareXML() (KESXmlMatch)
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskCompareMethodScriptElement, kKESPrefix + 15)		// document.kesTaskCompare() (KESTaskPart)
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskPutBackMethodScriptElement, kKESPrefix + 16)		// document.kesTaskPutBack()
DECLARE_PMID(kScriptInfoIDSpace, kKESReadPDFMethodScriptElement, kKESPrefix + 17)		// app.kesReadPDF() (KESPdfAsk)
DECLARE_PMID(kScriptInfoIDSpace, kKESExportPDFMethodScriptElement, kKESPrefix + 18)		// document / book.kesExportPDF() (KESExportPdf)
DECLARE_PMID(kScriptInfoIDSpace, kKESExportPDFPictureMethodScriptElement, kKESPrefix + 19)	// app.kesExportPDFPicture() (KESPdfAsk)
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskKeepMethodScriptElement, kKESPrefix + 20)		// document.kesTaskKeep() (KESTaskPart)
DECLARE_PMID(kScriptInfoIDSpace, kKESComparePDFMethodScriptElement, kKESPrefix + 21)	// app.kesComparePDF() (KESPdfAsk)
DECLARE_PMID(kScriptInfoIDSpace, kKESImportPDFCommentsMethodScriptElement, kKESPrefix + 22)	// document.kesImportPDFComments() (KESPdfComments)
DECLARE_PMID(kScriptInfoIDSpace, kKESImportStylesMethodScriptElement, kKESPrefix + 24)	// document.kesImportStyles() (KESImportStyles)
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedSwatchesPropertyScriptElement, kKESPrefix + 25)	// document.kesSelectedSwatches (KESPanelSelection)
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedLayersPropertyScriptElement, kKESPrefix + 26)	// document.kesSelectedLayers (KESPanelSelection)
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedHyperlinksPropertyScriptElement, kKESPrefix + 27)	// document.kesSelectedHyperlinks (KESPanelSelection)
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedBookmarksPropertyScriptElement, kKESPrefix + 28)	// document.kesSelectedBookmarks (KESPanelSelection)
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedConditionsPropertyScriptElement, kKESPrefix + 29)	// document.kesSelectedConditions (KESPanelSelection)
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedArticlesPropertyScriptElement, kKESPrefix + 30)	// document.kesSelectedArticles (KESPanelSelection)
DECLARE_PMID(kScriptInfoIDSpace, kKESEngraveMethodScriptElement, kKESPrefix + 31)	// pageItem.kesEngrave() (KESEngrave)
DECLARE_PMID(kScriptInfoIDSpace, kKESPlayMusicMethodScriptElement, kKESPrefix + 32)	// app.kesPlayMusic() (KESMusic)
DECLARE_PMID(kScriptInfoIDSpace, kKESStopMusicMethodScriptElement, kKESPrefix + 33)	// app.kesStopMusic()
DECLARE_PMID(kScriptInfoIDSpace, kKESPlaySoundMethodScriptElement, kKESPrefix + 34)	// app.kesPlaySound()
DECLARE_PMID(kScriptInfoIDSpace, kKESMusicPlayingPropertyScriptElement, kKESPrefix + 35)	// app.kesMusicPlaying
DECLARE_PMID(kScriptInfoIDSpace, kKESReadOfficeMethodScriptElement, kKESPrefix + 36)	// app.kesReadOffice() (KESOfficeAsk)
DECLARE_PMID(kScriptInfoIDSpace, kKESRubyMarksMethodScriptElement, kKESPrefix + 37)	// story / document / text .kesRubyMarks() (KESRubyMarks)
DECLARE_PMID(kScriptInfoIDSpace, kKESRubyFromMarksMethodScriptElement, kKESPrefix + 38)	// story / document / text .kesRubyFromMarks()
DECLARE_PMID(kScriptInfoIDSpace, kKESPageBoundsMethodScriptElement, kKESPrefix + 39)	// pageItem.kesPageBounds() (KESPagePlace)
DECLARE_PMID(kScriptInfoIDSpace, kKESSetPageBoundsMethodScriptElement, kKESPrefix + 40)	// pageItem.kesSetPageBounds()
// (+ 23 is free)
DECLARE_PMID(kScriptInfoIDSpace, kKESPlaceMusicMethodScriptElement, kKESPrefix + 41)	// page.kesPlaceMusic() (KESMusicScore)
DECLARE_PMID(kScriptInfoIDSpace, kKESPrintedNamePropertyScriptElement, kKESPrefix + 42)	// page.kesPrintedName (KESVerifyShared)
// next free ScriptInfoID: kKESPrefix + 43 (to + 255: both halves' - the UI half declares none)

// app.kesTaskStart() / document.kesTaskStart() - takes the task-start copy (KESScriptingDefs.h says why it is a method).
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskStartMethodScriptElement, kKESOldBand1Prefix + 10)
/** text.kesClearRuby() - takes ruby off the text it is called on, ALL THIRTY attributes of it (any text object).

	PUBLISHED BECAUSE A SCRIPT CANNOT DO IT: rubyFlag=false and rubyString="" leave the other overrides on the text (measured:
	rubyType), and the DOM has no way to REMOVE an override, only to write one. ClearOverridesCmd is C++ only.
*/
DECLARE_PMID(kScriptInfoIDSpace, kKESClearRubyMethodScriptElement, kKESOldBand1Prefix + 11)
/** character.kesRubyOn (read-only) - whether ruby is REALLY on this character.

	rubyFlag IS NOT THAT QUESTION. InDesign sets rubyFlag on a footnote marker by itself, with a
	control character as the reading - measured on a document where ruby had never been
	applied at all. A caller trusting rubyFlag counts ruby that does not exist and cannot be seen.
	This answers the question the caller meant: is there a reading here that a reader would see?
*/
DECLARE_PMID(kScriptInfoIDSpace, kKESRubyOnPropertyScriptElement, kKESOldBand1Prefix + 12)
/** character.kesRubyBase (read-only) - the base characters the ruby run at this character covers.

	THE READING ALONE DOES NOT SAY WHAT IT IS THE READING OF. rubyString gives the reading ("kohaku", in kana); this
	gives the base text (the two kanji it reads), so a script can report a run without walking back to find where it started.
	Empty when no visible ruby sits here.
*/
DECLARE_PMID(kScriptInfoIDSpace, kKESRubyBasePropertyScriptElement, kKESOldBand1Prefix + 13)
// Caption Setup in the DOM (KESCaptionPrefs.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESCaptionPreferencesObjectScriptElement, kKESOldBand1Prefix + 14)
DECLARE_PMID(kScriptInfoIDSpace, kKESCaptionPreferencesPropertyScriptElement, kKESOldBand1Prefix + 15)
DECLARE_PMID(kScriptInfoIDSpace, kKESFrameOffsetPropertyScriptElement, kKESOldBand1Prefix + 16)
DECLARE_PMID(kScriptInfoIDSpace, kKESCaptionParagraphStyleIDPropertyScriptElement, kKESOldBand1Prefix + 17)
DECLARE_PMID(kScriptInfoIDSpace, kKESCaptionLayerNamePropertyScriptElement, kKESOldBand1Prefix + 18)
DECLARE_PMID(kScriptInfoIDSpace, kKESGroupCaptionWithImagePropertyScriptElement, kKESOldBand1Prefix + 19)
DECLARE_PMID(kScriptInfoIDSpace, kKESCaptionAlignmentPropertyScriptElement, kKESOldBand1Prefix + 20)
DECLARE_PMID(kScriptInfoIDSpace, kKESGetNumInfoProvidersMethodScriptElement, kKESOldBand1Prefix + 21)
DECLARE_PMID(kScriptInfoIDSpace, kKESGetInfoProviderDescriptionStringMethodScriptElement, kKESOldBand1Prefix + 22)
DECLARE_PMID(kScriptInfoIDSpace, kKESCaptionLineObjectScriptElement, kKESOldBand1Prefix + 23)
DECLARE_PMID(kScriptInfoIDSpace, kKESAddCaptionLineMethodScriptElement, kKESOldBand1Prefix + 24)
DECLARE_PMID(kScriptInfoIDSpace, kKESRemoveCaptionLineMethodScriptElement, kKESOldBand1Prefix + 25)
DECLARE_PMID(kScriptInfoIDSpace, kKESBeforeStringPropertyScriptElement, kKESOldBand1Prefix + 26)
DECLARE_PMID(kScriptInfoIDSpace, kKESLinkInfoProviderNamePropertyScriptElement, kKESOldBand1Prefix + 27)
DECLARE_PMID(kScriptInfoIDSpace, kKESAfterStringPropertyScriptElement, kKESOldBand1Prefix + 28)
// A font's measures (KESFontMetrics.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESFontXHeightPropertyScriptElement, kKESOldBand1Prefix + 29)
DECLARE_PMID(kScriptInfoIDSpace, kKESFontCapHeightPropertyScriptElement, kKESOldBand1Prefix + 30)
DECLARE_PMID(kScriptInfoIDSpace, kKESFontAscentPropertyScriptElement, kKESOldBand1Prefix + 31)
DECLARE_PMID(kScriptInfoIDSpace, kKESFontDescentPropertyScriptElement, kKESOldBand1Prefix + 32)
DECLARE_PMID(kScriptInfoIDSpace, kKESFontEmBoxPropertyScriptElement, kKESOldBand1Prefix + 33)
DECLARE_PMID(kScriptInfoIDSpace, kKESFontIcfBoxPropertyScriptElement, kKESOldBand1Prefix + 34)
DECLARE_PMID(kScriptInfoIDSpace, kKESFontBoundingBoxPropertyScriptElement, kKESOldBand1Prefix + 35)
// text.kesInsertGlyph(glyph) - a glyph with no character of its own, as the Glyphs panel puts one in (KESScriptProvider.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESInsertGlyphMethodScriptElement, kKESOldBand1Prefix + 36)
// cell.kesParentPage / kesParentTextFrame, and the same on a row (KESTableWhere.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESParentPagePropertyScriptElement, kKESOldBand1Prefix + 37)
DECLARE_PMID(kScriptInfoIDSpace, kKESParentTextFramePropertyScriptElement, kKESOldBand1Prefix + 38)
// What the DOM cannot do and the user interface can (KESDomGaps.cpp): a QR code's kind, contents and colour; the
// book in front in the Book panel and its selected chapters; where a panel is; page items into an InCopy assignment.
DECLARE_PMID(kScriptInfoIDSpace, kKESQRCodeTypePropertyScriptElement, kKESOldBand1Prefix + 39)
DECLARE_PMID(kScriptInfoIDSpace, kKESQRCodeContentsPropertyScriptElement, kKESOldBand1Prefix + 40)
DECLARE_PMID(kScriptInfoIDSpace, kKESQRCodeColorPropertyScriptElement, kKESOldBand1Prefix + 41)
DECLARE_PMID(kScriptInfoIDSpace, kKESFrontBookPropertyScriptElement, kKESOldBand1Prefix + 42)
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedBookContentsPropertyScriptElement, kKESOldBand1Prefix + 43)
DECLARE_PMID(kScriptInfoIDSpace, kKESPlacementPropertyScriptElement, kKESOldBand1Prefix + 44)
DECLARE_PMID(kScriptInfoIDSpace, kKESIconicPropertyScriptElement, kKESOldBand1Prefix + 45)
DECLARE_PMID(kScriptInfoIDSpace, kKESClosedPropertyScriptElement, kKESOldBand1Prefix + 46)
DECLARE_PMID(kScriptInfoIDSpace, kKESAddContentMethodScriptElement, kKESOldBand1Prefix + 47)
// document.kesQRCodes - every QR code as its frame (KESDomGaps.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESQRCodesPropertyScriptElement, kKESOldBand1Prefix + 48)
// app.kesTrial(function) - run, then throw the step away (KESTrial.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESTrialMethodScriptElement, kKESOldBand1Prefix + 49)
// story.kesLastChange and the event kesAfterTextChange (KESTextEvents.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESLastChangePropertyScriptElement, kKESOldBand1Prefix + 50)
DECLARE_PMID(kScriptInfoIDSpace, kKESAfterTextChangeEventScriptElement, kKESOldBand1Prefix + 51)
// app.kesPointer / app.kesKeyDown(key) - the mouse and the keys as they are now (KESDomGaps.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESPointerPropertyScriptElement, kKESOldBand1Prefix + 54)
DECLARE_PMID(kScriptInfoIDSpace, kKESKeyDownMethodScriptElement, kKESOldBand1Prefix + 55)
// story.kesAppliedTOCStyle / tocStyle.kesStories and app.kesPDFPageCount(file).
DECLARE_PMID(kScriptInfoIDSpace, kKESAppliedTOCStylePropertyScriptElement, kKESOldBand1Prefix + 56)
DECLARE_PMID(kScriptInfoIDSpace, kKESTOCStoriesPropertyScriptElement, kKESOldBand1Prefix + 57)
DECLARE_PMID(kScriptInfoIDSpace, kKESPDFPageCountMethodScriptElement, kKESOldBand1Prefix + 58)
// layoutWindow.kesViewCenter / kesViewOrigin (the UI half's IKESUiReader::ViewLocation / ScrollView).
DECLARE_PMID(kScriptInfoIDSpace, kKESViewCenterPropertyScriptElement, kKESOldBand1Prefix + 59)
DECLARE_PMID(kScriptInfoIDSpace, kKESViewOriginPropertyScriptElement, kKESOldBand1Prefix + 60)
// dateVariablePreference.kesEmperorDate (KESDomGaps.cpp, KESSetEmperorDateCmd).
DECLARE_PMID(kScriptInfoIDSpace, kKESEmperorDatePropertyScriptElement, kKESOldBand1Prefix + 61)
// app.kesDefaultComposer / document.kesDefaultComposer (KESDomGaps.cpp, AccessDefaultComposer).
DECLARE_PMID(kScriptInfoIDSpace, kKESDefaultComposerPropertyScriptElement, kKESOldBand1Prefix + 62)
// pdfComment.kesText / kesTarget (KESDomGaps.cpp, CommentTarget).
DECLARE_PMID(kScriptInfoIDSpace, kKESCommentTextPropertyScriptElement, kKESOldBand1Prefix + 63)
DECLARE_PMID(kScriptInfoIDSpace, kKESCommentTargetPropertyScriptElement, kKESOldBand1Prefix + 64)
// Text pinned and followed through edits, copies kept and put back (KESDomGaps.cpp, ToolInDom).
DECLARE_PMID(kScriptInfoIDSpace, kKESPinMethodScriptElement, kKESOldBand1Prefix + 65)
DECLARE_PMID(kScriptInfoIDSpace, kKESPinnedMethodScriptElement, kKESOldBand1Prefix + 66)
DECLARE_PMID(kScriptInfoIDSpace, kKESUnpinMethodScriptElement, kKESOldBand1Prefix + 67)
DECLARE_PMID(kScriptInfoIDSpace, kKESPinsPropertyScriptElement, kKESOldBand1Prefix + 68)
DECLARE_PMID(kScriptInfoIDSpace, kKESKeepMethodScriptElement, kKESOldBand1Prefix + 69)
DECLARE_PMID(kScriptInfoIDSpace, kKESPutBackMethodScriptElement, kKESOldBand1Prefix + 70)
DECLARE_PMID(kScriptInfoIDSpace, kKESDropKeptMethodScriptElement, kKESOldBand1Prefix + 71)
DECLARE_PMID(kScriptInfoIDSpace, kKESKeptPropertyScriptElement, kKESOldBand1Prefix + 72)
// footnote/endnote.kesNumber / kesNumberText / kesNoteNumberText (KESDomGaps.cpp, NoteNumber).
DECLARE_PMID(kScriptInfoIDSpace, kKESNoteNumberPropertyScriptElement, kKESOldBand1Prefix + 73)
DECLARE_PMID(kScriptInfoIDSpace, kKESNoteNumberTextPropertyScriptElement, kKESOldBand1Prefix + 74)
DECLARE_PMID(kScriptInfoIDSpace, kKESNoteNumberInNotePropertyScriptElement, kKESOldBand1Prefix + 75)
// layoutWindow.kesItemAt (KESDomGaps.cpp, ItemAt).
DECLARE_PMID(kScriptInfoIDSpace, kKESItemAtMethodScriptElement, kKESOldBand1Prefix + 76)
// hyperlink.kesAltText (KESDomGaps.cpp, AccessHyperlinkAltText).
DECLARE_PMID(kScriptInfoIDSpace, kKESHyperlinkAltTextPropertyScriptElement, kKESOldBand1Prefix + 77)
// style.kesShortcut (KESDomGaps.cpp, AccessStyleShortcut).
DECLARE_PMID(kScriptInfoIDSpace, kKESStyleShortcutPropertyScriptElement, kKESOldBand1Prefix + 78)
// document.kesStyleForShortcut (KESDomGaps.cpp, StyleForShortcut).
DECLARE_PMID(kScriptInfoIDSpace, kKESStyleForShortcutMethodScriptElement, kKESOldBand1Prefix + 79)
// The Keyboard Shortcuts dialog's work as the DOM (KESShortcutsDom.cpp; the UI half's IKESUiReader).
DECLARE_PMID(kScriptInfoIDSpace, kKESActionShortcutsPropertyScriptElement, kKESOldBand1Prefix + 80)
DECLARE_PMID(kScriptInfoIDSpace, kKESAddShortcutMethodScriptElement, kKESOldBand1Prefix + 81)
DECLARE_PMID(kScriptInfoIDSpace, kKESRemoveShortcutMethodScriptElement, kKESOldBand1Prefix + 82)
DECLARE_PMID(kScriptInfoIDSpace, kKESActionIDForShortcutMethodScriptElement, kKESOldBand1Prefix + 83)
DECLARE_PMID(kScriptInfoIDSpace, kKESShortcutContextsPropertyScriptElement, kKESOldBand1Prefix + 84)
DECLARE_PMID(kScriptInfoIDSpace, kKESAllShortcutsPropertyScriptElement, kKESOldBand1Prefix + 85)
DECLARE_PMID(kScriptInfoIDSpace, kKESShortcutSetsPropertyScriptElement, kKESOldBand1Prefix + 86)
DECLARE_PMID(kScriptInfoIDSpace, kKESNewShortcutSetMethodScriptElement, kKESOldBand1Prefix + 87)
DECLARE_PMID(kScriptInfoIDSpace, kKESDeleteShortcutSetMethodScriptElement, kKESOldBand1Prefix + 88)
// layoutWindow.kesSplit / document.kesLayoutWindow(n) (KESLayoutWindowsDom.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESSplitPropertyScriptElement, kKESOldBand1Prefix + 89)
DECLARE_PMID(kScriptInfoIDSpace, kKESLayoutWindowMethodScriptElement, kKESOldBand1Prefix + 90)
// story.kesMissingGlyphs (KESMissingGlyphs.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESMissingGlyphsPropertyScriptElement, kKESOldBand1Prefix + 91)
// RETIRED: kKESOldBand1Prefix + 92 - kesFindMissingGlyphs. Not to be used again.
// pageItem.kesWidth / kesHeight - the Transform panel's W and H (KESItemSize.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESWidthPropertyScriptElement, kKESOldBand1Prefix + 93)
DECLARE_PMID(kScriptInfoIDSpace, kKESHeightPropertyScriptElement, kKESOldBand1Prefix + 94)
// line.kesHjViolation / kesHyphenationViolation / kesKeepsViolation / kesTightness - what the composer said of a line
// (KESLineViolations.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESHJViolationPropertyScriptElement, kKESOldBand1Prefix + 95)
DECLARE_PMID(kScriptInfoIDSpace, kKESHyphenationViolationPropertyScriptElement, kKESOldBand1Prefix + 96)
DECLARE_PMID(kScriptInfoIDSpace, kKESKeepsViolationPropertyScriptElement, kKESOldBand1Prefix + 97)
DECLARE_PMID(kScriptInfoIDSpace, kKESTightnessPropertyScriptElement, kKESOldBand1Prefix + 98)
// object.kesLabels (KESLabels.cpp); document.kesSelectedPages (KESLayoutWindowsDom.cpp; the UI half's
// IKESUiReader::PagesPanelSelection).
DECLARE_PMID(kScriptInfoIDSpace, kKESLabelsPropertyScriptElement, kKESOldBand1Prefix + 99)
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedPagesPropertyScriptElement, kKESOldBand1Prefix + 100)
// line.kesEndsWithHyphen - the line ends in a hyphen, the composer's or the text's (KESLineViolations.cpp, IWaxLine).
DECLARE_PMID(kScriptInfoIDSpace, kKESEndsWithHyphenPropertyScriptElement, kKESOldBand1Prefix + 101)
// cell.kesGeometricBounds (KESTableWhere::RulerBox) and pageItem.kesX / kesY - the Transform panel's X and Y (KESItemSize).
DECLARE_PMID(kScriptInfoIDSpace, kKESGeometricBoundsPropertyScriptElement, kKESOldBand1Prefix + 102)
DECLARE_PMID(kScriptInfoIDSpace, kKESXPropertyScriptElement, kKESOldBand1Prefix + 103)
DECLARE_PMID(kScriptInfoIDSpace, kKESYPropertyScriptElement, kKESOldBand1Prefix + 104)
// image.kesPixelWidth / kesPixelHeight and pageItem.kesPathLength (KESItemFacts.cpp).
DECLARE_PMID(kScriptInfoIDSpace, kKESPixelWidthPropertyScriptElement, kKESOldBand1Prefix + 105)
DECLARE_PMID(kScriptInfoIDSpace, kKESPixelHeightPropertyScriptElement, kKESOldBand1Prefix + 106)
DECLARE_PMID(kScriptInfoIDSpace, kKESPathLengthPropertyScriptElement, kKESOldBand1Prefix + 107)
// RETIRED: kKESOldBand1Prefix + 109, + 110, + 111 - a document's internal stories: a script reading a table cell of a story no
// frame holds crashes InDesign, and no way was found to shut every road to it. Not to be used again.
// story.kesChangeCounts / document.kesChangeCount - has it changed since it was last looked at (KESDomGaps).
DECLARE_PMID(kScriptInfoIDSpace, kKESStoryChangeCountPropertyScriptElement, kKESOldBand1Prefix + 112)
DECLARE_PMID(kScriptInfoIDSpace, kKESDocumentChangeCountPropertyScriptElement, kKESOldBand1Prefix + 113)
// story.kesTaskStartContents - the task start's text, copied out (KESTaskStartDom).
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskStartContentsPropertyScriptElement, kKESOldBand1Prefix + 114)
// pageItem.kesContains / kesOverlaps - hit tests and geometry without drawing (KESGeometry).
DECLARE_PMID(kScriptInfoIDSpace, kKESContainsMethodScriptElement, kKESOldBand1Prefix + 115)
DECLARE_PMID(kScriptInfoIDSpace, kKESOverlapsMethodScriptElement, kKESOldBand1Prefix + 116)
// text.kesCaret / kesCaretLine - where a text's caret stands (KESCaret).
DECLARE_PMID(kScriptInfoIDSpace, kKESCaretPropertyScriptElement, kKESOldBand1Prefix + 117)
DECLARE_PMID(kScriptInfoIDSpace, kKESCaretLinePropertyScriptElement, kKESOldBand1Prefix + 118)
// document.kesSelectedLinks - the Links panel's selection (KESLayoutWindowsDom / the UI half's LinksPanelSelection).
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedLinksPropertyScriptElement, kKESOldBand1Prefix + 119)
// app.kesSendSelection(): the selection's queued messages sent now.
DECLARE_PMID(kScriptInfoIDSpace, kKESSendSelectionMethodScriptElement, kKESOldBand1Prefix + 120)
// app.kesClipboardText: the clipboard's text, read and set.
DECLARE_PMID(kScriptInfoIDSpace, kKESClipboardTextPropertyScriptElement, kKESOldBand1Prefix + 121)
// story / document / text .kesSpellingErrors (KESSpelling.cpp): the words InDesign's spelling record marks.
DECLARE_PMID(kScriptInfoIDSpace, kKESSpellingErrorsPropertyScriptElement, kKESOldBand1Prefix + 122)
// pageItem.kesOverride(page) (KESMasterOverride.cpp): a master item overridden where InDesign's own UI puts it.
DECLARE_PMID(kScriptInfoIDSpace, kKESOverrideMethodScriptElement, kKESOldBand1Prefix + 123)
// app.kesResetWarningDialogs() (KESDomGaps); story.kesLocked (KESStoryLock); crossReferenceSource.kesOutOfDate /
//  kesDestinationState / kesUpdatedContents (KESXRefState); pdf.kesHasTransparency / kesSpotColors (KESItemFacts); row / column
//  .kesMove / kesDuplicate (KESTableMove); language.kesIsWordCorrect / kesSpellingSuggestions / kesSynonyms / kesAntonyms
// (KESLanguageWords); page.kesInksAt (KESInksAt).
DECLARE_PMID(kScriptInfoIDSpace, kKESResetWarningDialogsMethodScriptElement, kKESOldBand1Prefix + 124)
DECLARE_PMID(kScriptInfoIDSpace, kKESLockedPropertyScriptElement, kKESOldBand1Prefix + 125)
DECLARE_PMID(kScriptInfoIDSpace, kKESOutOfDatePropertyScriptElement, kKESOldBand1Prefix + 126)
DECLARE_PMID(kScriptInfoIDSpace, kKESDestinationStatePropertyScriptElement, kKESOldBand1Prefix + 127)
DECLARE_PMID(kScriptInfoIDSpace, kKESUpdatedContentsPropertyScriptElement, kKESOldBand1Prefix + 128)
DECLARE_PMID(kScriptInfoIDSpace, kKESHasTransparencyPropertyScriptElement, kKESOldBand1Prefix + 129)
DECLARE_PMID(kScriptInfoIDSpace, kKESSpotColorsPropertyScriptElement, kKESOldBand1Prefix + 130)
DECLARE_PMID(kScriptInfoIDSpace, kKESMoveMethodScriptElement, kKESOldBand1Prefix + 131)
DECLARE_PMID(kScriptInfoIDSpace, kKESDuplicateMethodScriptElement, kKESOldBand1Prefix + 132)
DECLARE_PMID(kScriptInfoIDSpace, kKESIsWordCorrectMethodScriptElement, kKESOldBand1Prefix + 133)
DECLARE_PMID(kScriptInfoIDSpace, kKESSpellingSuggestionsMethodScriptElement, kKESOldBand1Prefix + 134)
DECLARE_PMID(kScriptInfoIDSpace, kKESSynonymsMethodScriptElement, kKESOldBand1Prefix + 135)
DECLARE_PMID(kScriptInfoIDSpace, kKESAntonymsMethodScriptElement, kKESOldBand1Prefix + 136)
DECLARE_PMID(kScriptInfoIDSpace, kKESInksAtMethodScriptElement, kKESOldBand1Prefix + 137)
DECLARE_PMID(kScriptInfoIDSpace, kKESPixelHashMethodScriptElement, kKESOldBand1Prefix + 138)
DECLARE_PMID(kScriptInfoIDSpace, kKESPixelHashGridMethodScriptElement, kKESOldBand1Prefix + 139)
DECLARE_PMID(kScriptInfoIDSpace, kKESUseCountPropertyScriptElement, kKESOldBand1Prefix + 140)	// paragraph/characterStyle.kesUseCount
DECLARE_PMID(kScriptInfoIDSpace, kKESDocNamePropertyScriptElement, kKESOldBand1Prefix + 141)	// document.kesName
DECLARE_PMID(kScriptInfoIDSpace, kKESWordCountPropertyScriptElement, kKESOldBand1Prefix + 142)	// document / story.kesWordCount
DECLARE_PMID(kScriptInfoIDSpace, kKESTextCountsPropertyScriptElement, kKESOldBand1Prefix + 143)	// document / story.kesTextCounts
DECLARE_PMID(kScriptInfoIDSpace, kKESLayerCompsPropertyScriptElement, kKESOldBand1Prefix + 144)	// image.kesLayerComps
DECLARE_PMID(kScriptInfoIDSpace, kKESLayerCompPropertyScriptElement, kKESOldBand1Prefix + 145)	// image.kesLayerComp
DECLARE_PMID(kScriptInfoIDSpace, kKESOffsetPathMethodScriptElement, kKESOldBand1Prefix + 146)	// pageItem.kesOffsetPath
DECLARE_PMID(kScriptInfoIDSpace, kKESOutlineStrokeMethodScriptElement, kKESOldBand1Prefix + 147)	// pageItem.kesOutlineStroke
DECLARE_PMID(kScriptInfoIDSpace, kKESRunInStylesPropertyScriptElement, kKESOldBand1Prefix + 148)	// text / story.kesRunInStyles
DECLARE_PMID(kScriptInfoIDSpace, kKESGlyphIDPropertyScriptElement, kKESOldBand1Prefix + 149)	// character.kesGlyphID
DECLARE_PMID(kScriptInfoIDSpace, kKESActualFontPropertyScriptElement, kKESOldBand1Prefix + 150)	// character.kesActualFont
DECLARE_PMID(kScriptInfoIDSpace, kKESLineBoxesPropertyScriptElement, kKESOldBand1Prefix + 151)	// text.kesLineBoxes
DECLARE_PMID(kScriptInfoIDSpace, kKESUsesTransparencyPropertyScriptElement, kKESOldBand1Prefix + 152)	// spread / page / pageItem.kesUsesTransparency
DECLARE_PMID(kScriptInfoIDSpace, kKESHyphenateMethodScriptElement, kKESOldBand1Prefix + 153)	// language.kesHyphenate
DECLARE_PMID(kScriptInfoIDSpace, kKESOverridesPropertyScriptElement, kKESOldBand1Prefix + 154)	// text / story.kesOverrides
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskEndMethodScriptElement, kKESOldBand1Prefix + 155)	// app.kesTaskEnd()
DECLARE_PMID(kScriptInfoIDSpace, kKESMiniSaveIntervalPropertyScriptElement, kKESOldBand1Prefix + 156)	// document / app.kesMiniSaveInterval
DECLARE_PMID(kScriptInfoIDSpace, kKESSpotChannelsPropertyScriptElement, kKESOldBand1Prefix + 157)	// image.kesSpotChannels
DECLARE_PMID(kScriptInfoIDSpace, kKESSelectedPathPointsPropertyScriptElement, kKESOldBand1Prefix + 158)	// app.kesSelectedPathPoints
DECLARE_PMID(kScriptInfoIDSpace, kKESPathPointSelectedPropertyScriptElement, kKESOldBand1Prefix + 159)	// pathPoint.kesSelected
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskChangesMethodScriptElement, kKESOldBand1Prefix + 160)	// app.kesTaskChanges()
DECLARE_PMID(kScriptInfoIDSpace, kKESIdmlValueMethodScriptElement, kKESOldBand1Prefix + 161)	// app.kesIdmlValue(object, name)
DECLARE_PMID(kScriptInfoIDSpace, kKESSetIdmlValueMethodScriptElement, kKESOldBand1Prefix + 162)	// app.kesSetIdmlValue(object, name, value)
DECLARE_PMID(kScriptInfoIDSpace, kKESUseMasterGridPropertyScriptElement, kKESOldBand1Prefix + 163)	// page.kesUseMasterGrid
DECLARE_PMID(kScriptInfoIDSpace, kKESGridStartingPointPropertyScriptElement, kKESOldBand1Prefix + 164)	// page.kesGridStartingPoint
DECLARE_PMID(kScriptInfoIDSpace, kKESAfterCommandEventScriptElement, kKESOldBand1Prefix + 165)	// the event kesAfterCommand
DECLARE_PMID(kScriptInfoIDSpace, kKESWatchCommandMethodScriptElement, kKESOldBand1Prefix + 166)	// app.kesWatchCommand
DECLARE_PMID(kScriptInfoIDSpace, kKESUnwatchCommandMethodScriptElement, kKESOldBand1Prefix + 167)	// app.kesUnwatchCommand
DECLARE_PMID(kScriptInfoIDSpace, kKESWatchedCommandsPropertyScriptElement, kKESOldBand1Prefix + 168)	// app.kesWatchedCommands
DECLARE_PMID(kScriptInfoIDSpace, kKESLastCommandPropertyScriptElement, kKESOldBand1Prefix + 169)	// document.kesLastCommand
DECLARE_PMID(kScriptInfoIDSpace, kKESExportTIFFMethodScriptElement, kKESOldBand1Prefix + 170)	// page / spread / pageItem.kesExportTIFF
DECLARE_PMID(kScriptInfoIDSpace, kKESExportWebPMethodScriptElement, kKESOldBand1Prefix + 171)	// page / spread / pageItem.kesExportWebP
DECLARE_PMID(kScriptInfoIDSpace, kKESUnicodeNameMethodScriptElement, kKESOldBand1Prefix + 172)	// app.kesUnicodeName
DECLARE_PMID(kScriptInfoIDSpace, kKESGuessEncodingMethodScriptElement, kKESOldBand1Prefix + 173)	// app.kesGuessEncoding
DECLARE_PMID(kScriptInfoIDSpace, kKESFontVendorPropertyScriptElement, kKESOldBand1Prefix + 174)	// font.kesVendor
DECLARE_PMID(kScriptInfoIDSpace, kKESFontCopyrightPropertyScriptElement, kKESOldBand1Prefix + 175)	// font.kesCopyright
DECLARE_PMID(kScriptInfoIDSpace, kKESFontLicenseURLPropertyScriptElement, kKESOldBand1Prefix + 176)	// font.kesLicenseURL
DECLARE_PMID(kScriptInfoIDSpace, kKESFontFromAdobeFontsPropertyScriptElement, kKESOldBand1Prefix + 177)	// font.kesFromAdobeFonts
DECLARE_PMID(kScriptInfoIDSpace, kKESFontHasColorGlyphsPropertyScriptElement, kKESOldBand1Prefix + 178)	// font.kesHasColorGlyphs
DECLARE_PMID(kScriptInfoIDSpace, kKESFontIsEmojiPropertyScriptElement, kKESOldBand1Prefix + 179)	// font.kesIsEmojiFont
DECLARE_PMID(kScriptInfoIDSpace, kKESFontInstallTimePropertyScriptElement, kKESOldBand1Prefix + 180)	// font.kesInstallTime
DECLARE_PMID(kScriptInfoIDSpace, kKESPlugInsPropertyScriptElement, kKESOldBand1Prefix + 181)	// app.kesPlugIns
DECLARE_PMID(kScriptInfoIDSpace, kKESPlugInsWithDataPropertyScriptElement, kKESOldBand1Prefix + 182)	// document.kesPlugInsWithData
DECLARE_PMID(kScriptInfoIDSpace, kKESExportSVGMethodScriptElement, kKESOldBand1Prefix + 183)	// pageItem.kesExportSVG
DECLARE_PMID(kScriptInfoIDSpace, kKESSmoothPathMethodScriptElement, kKESOldBand1Prefix + 184)	// pageItem.kesSmoothPath
DECLARE_PMID(kScriptInfoIDSpace, kKESEpubCoverAltTextPropertyScriptElement, kKESOldBand1Prefix + 185)	// document.kesEpubCoverAltText
DECLARE_PMID(kScriptInfoIDSpace, kKESEpubPageBreakSourcePropertyScriptElement, kKESOldBand1Prefix + 186)	// document.kesEpubPageBreakSource
DECLARE_PMID(kScriptInfoIDSpace, kKESEpubPageBreakSourceTextPropertyScriptElement, kKESOldBand1Prefix + 187)	// document.kesEpubPageBreakSourceText
DECLARE_PMID(kScriptInfoIDSpace, kKESInflateMethodScriptElement, kKESOldBand1Prefix + 189)	// app.kesInflate
DECLARE_PMID(kScriptInfoIDSpace, kKESPDFPageBoxesMethodScriptElement, kKESOldBand1Prefix + 190)	// app.kesPDFPageBoxes
DECLARE_PMID(kScriptInfoIDSpace, kKESPDFSourcePagesMethodScriptElement, kKESOldBand1Prefix + 191)	// app.kesPDFSourcePages
DECLARE_PMID(kScriptInfoIDSpace, kKESPlotMethodScriptElement, kKESOldBand1Prefix + 192)	// pageItem.kesPlot
DECLARE_PMID(kScriptInfoIDSpace, kKESShapeMethodScriptElement, kKESOldBand1Prefix + 193)	// pageItem.kesShape
DECLARE_PMID(kScriptInfoIDSpace, kKESShapesPropertyScriptElement, kKESOldBand1Prefix + 194)	// app.kesShapes
DECLARE_PMID(kScriptInfoIDSpace, kKESDrawPartMethodScriptElement, kKESOldBand1Prefix + 195)	// pageItem.kesDrawPart
DECLARE_PMID(kScriptInfoIDSpace, kKESPointsAlongMethodScriptElement, kKESOldBand1Prefix + 196)	// pageItem.kesPointsAlong
DECLARE_PMID(kScriptInfoIDSpace, kKESShowNowMethodScriptElement, kKESOldBand1Prefix + 197)	// app.kesShowNow
DECLARE_PMID(kScriptInfoIDSpace, kKESStyleEachMethodScriptElement, kKESOldBand1Prefix + 198)	// text.kesStyleEach
DECLARE_PMID(kScriptInfoIDSpace, kKESMorphMethodScriptElement, kKESOldBand1Prefix + 199)	// pageItem.kesMorph
DECLARE_PMID(kScriptInfoIDSpace, kKESWorkOutMethodScriptElement, kKESOldBand1Prefix + 200)	// app.kesWorkOut
DECLARE_PMID(kScriptInfoIDSpace, kKESRoundPathMethodScriptElement, kKESOldBand1Prefix + 201)	// pageItem.kesRoundPath
DECLARE_PMID(kScriptInfoIDSpace, kKESWarpMethodScriptElement, kKESOldBand1Prefix + 202)	// pageItem.kesWarp
DECLARE_PMID(kScriptInfoIDSpace, kKESColorFromMethodScriptElement, kKESOldBand1Prefix + 203)	// text.kesColorFrom
DECLARE_PMID(kScriptInfoIDSpace, kKESVerticalPropertyScriptElement, kKESOldBand1Prefix + 204)	// story.kesVertical
DECLARE_PMID(kScriptInfoIDSpace, kKESTypeEachMethodScriptElement, kKESOldBand1Prefix + 205)	// text.kesTypeEach
DECLARE_PMID(kScriptInfoIDSpace, kKESInkPropertyScriptElement, kKESOldBand1Prefix + 206)	// text.kesInk
DECLARE_PMID(kScriptInfoIDSpace, kKESColorsAtMethodScriptElement, kKESOldBand1Prefix + 207)	// pageItem.kesColorsAt
DECLARE_PMID(kScriptInfoIDSpace, kKESTaperMethodScriptElement, kKESOldBand1Prefix + 208)	// pageItem.kesTaper
DECLARE_PMID(kScriptInfoIDSpace, kKESRecordWebPMethodScriptElement, kKESOldBand1Prefix + 209)	// x.kesRecordWebP
DECLARE_PMID(kScriptInfoIDSpace, kKESRecordEndMethodScriptElement, kKESOldBand1Prefix + 210)	// app.kesRecordEnd
DECLARE_PMID(kScriptInfoIDSpace, kKESDotsMethodScriptElement, kKESOldBand1Prefix + 211)	// pageItem.kesDots
DECLARE_PMID(kScriptInfoIDSpace, kKESDoPythonMethodScriptElement, kKESOldBand1Prefix + 212)	// app.kesDoPython
DECLARE_PMID(kScriptInfoIDSpace, kKESPutEachMethodScriptElement, kKESOldBand1Prefix + 213)	// app.kesPutEach
// RETIRED: kKESOldBand1Prefix + 214 - app.kesFall. Not to be used again.
DECLARE_PMID(kScriptInfoIDSpace, kKESTurnMethodScriptElement, kKESOldBand1Prefix + 215)	// pageItem.kesTurn
// The fixed words as enumerations (KESEnumWords.cpp): KES's own types.
DECLARE_PMID(kScriptInfoIDSpace, kKESShapeNameEnumScriptElement, kKESOldBand1Prefix + 216)	// KesShapeName
DECLARE_PMID(kScriptInfoIDSpace, kKESItemPartEnumScriptElement, kKESOldBand1Prefix + 218)	// KesItemPart
DECLARE_PMID(kScriptInfoIDSpace, kKESTightnessEnumScriptElement, kKESOldBand1Prefix + 219)	// KesTightness
DECLARE_PMID(kScriptInfoIDSpace, kKESDestinationStateEnumScriptElement, kKESOldBand1Prefix + 220)	// KesDestinationState
DECLARE_PMID(kScriptInfoIDSpace, kKESPlugInStateEnumScriptElement, kKESOldBand1Prefix + 221)	// KesPlugInState
DECLARE_PMID(kScriptInfoIDSpace, kKESPlugInImportanceEnumScriptElement, kKESOldBand1Prefix + 222)	// KesPlugInImportance
DECLARE_PMID(kScriptInfoIDSpace, kKESSpellingErrorKindEnumScriptElement, kKESOldBand1Prefix + 223)	// KesSpellingErrorKind
DECLARE_PMID(kScriptInfoIDSpace, kKESEpubPageBreakSourceEnumScriptElement, kKESOldBand1Prefix + 224)	// KesEpubPageBreakSource
DECLARE_PMID(kScriptInfoIDSpace, kKESSolidMethodScriptElement, kKESOldBand1Prefix + 225)	// group.kesSolid
DECLARE_PMID(kScriptInfoIDSpace, kKESPlaceSvgMethodScriptElement, kKESOldBand1Prefix + 226)	// page.kesPlaceSVG (KESSvgPlace)
DECLARE_PMID(kScriptInfoIDSpace, kKESConvertSvgMethodScriptElement, kKESOldBand1Prefix + 227)	// svg.kesConvertToPaths (KESSvgPlace)
DECLARE_PMID(kScriptInfoIDSpace, kKESOnCommandMethodScriptElement, kKESOldBand1Prefix + 228)	// app.kesOnCommand (KESCommandEvents)
DECLARE_PMID(kScriptInfoIDSpace, kKESQueryMethodScriptElement, kKESOldBand1Prefix + 229)	// document.kesQuery (KESIndex)
DECLARE_PMID(kScriptInfoIDSpace, kKESIndexTableMethodScriptElement, kKESOldBand1Prefix + 230)	// document.kesIndexTable (KESIndex)
DECLARE_PMID(kScriptInfoIDSpace, kKESGraphicFontsPropertyScriptElement, kKESOldBand1Prefix + 231)	// document.kesGraphicFonts (KESItemFacts)
DECLARE_PMID(kScriptInfoIDSpace, kKESObjectCountsPropertyScriptElement, kKESOldBand1Prefix + 232)	// document.kesObjectCounts (KESPlugIns)
DECLARE_PMID(kScriptInfoIDSpace, kKESListObjectsMethodScriptElement, kKESOldBand1Prefix + 233)	// document.kesListObjects (KESPlugIns)
DECLARE_PMID(kScriptInfoIDSpace, kKESDefaultsSizePropertyScriptElement, kKESOldBand1Prefix + 234)	// app.kesDefaultsSize (KESDefaultsSize)
DECLARE_PMID(kScriptInfoIDSpace, kKESPlugInListPropertyScriptElement, kKESOldBand1Prefix + 235)	// app.kesPlugInList (KESPlugInManager)
DECLARE_PMID(kScriptInfoIDSpace, kKESPlugInDetailsMethodScriptElement, kKESOldBand1Prefix + 236)	// app.kesPlugInDetails (KESPlugInManager)
// RETIRED: + 237, + 238 - app.kesTurnOffPlugIns, kesTurnOnPlugIns (a script edits PluginConfig.txt itself). Not to be used again.
DECLARE_PMID(kScriptInfoIDSpace, kKESPlugInKindEnumScriptElement, kKESOldBand1Prefix + 239)	// KesPlugInKind (KESPlugInManager)
// RETIRED: + 240, + 241 - app.kesShowInExplorer, kesBackUpPlugInConfig. Not to be used again.
DECLARE_PMID(kScriptInfoIDSpace, kKESOverlappingItemsMethodScriptElement, kKESOldBand1Prefix + 242)	// document / pageItem.kesOverlappingItems (KESSpatial)
DECLARE_PMID(kScriptInfoIDSpace, kKESNearestItemsMethodScriptElement, kKESOldBand1Prefix + 243)	// pageItem.kesNearestItems (KESSpatial)
DECLARE_PMID(kScriptInfoIDSpace, kKESItemsLeavingMethodScriptElement, kKESOldBand1Prefix + 244)	// document.kesItemsLeaving (KESSpatial)
DECLARE_PMID(kScriptInfoIDSpace, kKESDuplicateItemsMethodScriptElement, kKESOldBand1Prefix + 245)	// document.kesDuplicateItems (KESSpatial)
DECLARE_PMID(kScriptInfoIDSpace, kKESWithViewsHeldMethodScriptElement, kKESOldBand1Prefix + 246)	// app.kesWithViewsHeld (KESTrial::RunPlain)
DECLARE_PMID(kScriptInfoIDSpace, kKESScreenBoundsPropertyScriptElement, kKESOldBand1Prefix + 247)	// panel.kesScreenBounds
DECLARE_PMID(kScriptInfoIDSpace, kKESXPathMethodScriptElement, kKESOldBand1Prefix + 248)	// document.kesXPath (KESXPath)
DECLARE_PMID(kScriptInfoIDSpace, kKESKinsokuPropertyScriptElement, kKESOldBand1Prefix + 249)	// line.kesKinsoku (KESLineViolations)
DECLARE_PMID(kScriptInfoIDSpace, kKESOverhangPropertyScriptElement, kKESOldBand1Prefix + 250)	// line.kesOverhang (KESLineViolations)
DECLARE_PMID(kScriptInfoIDSpace, kKESKinsokuEnumScriptElement, kKESOldBand1Prefix + 251)	// KesKinsoku
DECLARE_PMID(kScriptInfoIDSpace, kKESAfterDoubleClickEventScriptElement, kKESOldBand1Prefix + 252)	// kesAfterDoubleClick (KESClickEvents)
DECLARE_PMID(kScriptInfoIDSpace, kKESAfterMiddleClickEventScriptElement, kKESOldBand1Prefix + 253)	// kesAfterMiddleClick
DECLARE_PMID(kScriptInfoIDSpace, kKESLastClickPropertyScriptElement, kKESOldBand1Prefix + 254)	// app.kesLastClick
DECLARE_PMID(kScriptInfoIDSpace, kKESAkiPropertyScriptElement, kKESOldBand1Prefix + 255)	// text.kesAki (KESAki)
DECLARE_PMID(kScriptInfoIDSpace, kKESFontUnderlineOffsetPropertyScriptElement, kKESOldBand2Prefix + 0)	// font.kesUnderlineOffset (KESFontMetrics)
DECLARE_PMID(kScriptInfoIDSpace, kKESFontUnderlineWeightPropertyScriptElement, kKESOldBand2Prefix + 1)	// font.kesUnderlineWeight
DECLARE_PMID(kScriptInfoIDSpace, kKESMoveIntoMethodScriptElement, kKESOldBand2Prefix + 2)			// pageItem.kesMoveInto (KESMoveInto)
DECLARE_PMID(kScriptInfoIDSpace, kKESRecentFilesPropertyScriptElement, kKESOldBand2Prefix + 3)		// app.kesRecentFiles (KESRecentFiles)
DECLARE_PMID(kScriptInfoIDSpace, kKESAddRecentFilesMethodScriptElement, kKESOldBand2Prefix + 4)		// app.kesAddRecentFiles
DECLARE_PMID(kScriptInfoIDSpace, kKESRemoveRecentFilesMethodScriptElement, kKESOldBand2Prefix + 5)	// app.kesRemoveRecentFiles
DECLARE_PMID(kScriptInfoIDSpace, kKESWindowBoundsPropertyScriptElement, kKESOldBand2Prefix + 6)		// app.kesWindowBounds (KESAppWindow)
DECLARE_PMID(kScriptInfoIDSpace, kKESWindowStatePropertyScriptElement, kKESOldBand2Prefix + 7)		// app.kesWindowState
DECLARE_PMID(kScriptInfoIDSpace, kKESWindowStateKindEnumScriptElement, kKESOldBand2Prefix + 8)		// KesWindowStateKind
DECLARE_PMID(kScriptInfoIDSpace, kKESRememberWindowPlacePropertyScriptElement, kKESOldBand2Prefix + 9)	// app.kesRememberWindowPlace
DECLARE_PMID(kScriptInfoIDSpace, kKESPageReferencesPropertyScriptElement, kKESOldBand2Prefix + 10)	// story / text .kesPageReferences (KESPageReferences)
DECLARE_PMID(kScriptInfoIDSpace, kKESMissingMarkGlyphsPropertyScriptElement, kKESOldBand2Prefix + 12)	// story.kesMissingMarkGlyphs (KESMissingGlyphs)
// RETIRED: kKESOldBand2Prefix + 11 - font.kesMissingCharacters, then kesMissingGlyphsUnsure. Not to be used again.
DECLARE_PMID(kScriptInfoIDSpace, kKESShowCommandLogMethodScriptElement, kKESOldBand2Prefix + 13)	// app.kesShowCommandLog
DECLARE_PMID(kScriptInfoIDSpace, kKESWatchActionsPropertyScriptElement, kKESOldBand2Prefix + 14)	// app.kesWatchActions (KESRecentActions)
DECLARE_PMID(kScriptInfoIDSpace, kKESRecentActionsPropertyScriptElement, kKESOldBand2Prefix + 15)	// app.kesRecentActions
DECLARE_PMID(kScriptInfoIDSpace, kKESRepeatActionMethodScriptElement, kKESOldBand2Prefix + 16)	// app.kesRepeatAction
DECLARE_PMID(kScriptInfoIDSpace, kKESAfterRecentActionsChangeEventScriptElement, kKESOldBand2Prefix + 17)	// the event kesAfterRecentActionsChange
// + 18 to + 25 are not free: given to elements that are not in this build.
// What InDesign skipped reading an IDML or a snippet - KESImportProblems.
DECLARE_PMID(kScriptInfoIDSpace, kKESImportProblemsPropertyScriptElement, kKESOldBand2Prefix + 26)	// app.kesImportProblems
DECLARE_PMID(kScriptInfoIDSpace, kKESImportAlertPropertyScriptElement, kKESOldBand2Prefix + 27)		// app.kesImportAlert
DECLARE_PMID(kScriptInfoIDSpace, kKESCheckFileMethodScriptElement, kKESOldBand2Prefix + 28)		// app.kesCheckFile
// What InDesign's reader said that is harmless - KESImportProblems.
DECLARE_PMID(kScriptInfoIDSpace, kKESImportMessagesPropertyScriptElement, kKESOldBand2Prefix + 30)	// app.kesImportMessages
DECLARE_PMID(kScriptInfoIDSpace, kKESImportAlertHarmlessPropertyScriptElement, kKESOldBand2Prefix + 31)	// app.kesImportAlertHarmless
// A document's own task start - KESTaskSource.
DECLARE_PMID(kScriptInfoIDSpace, kKESTaskStartStampPropertyScriptElement, kKESOldBand2Prefix + 32)	// document.kesTaskStartStamp
DECLARE_PMID(kScriptInfoIDSpace, kKESMissingFontsPropertyScriptElement, kKESOldBand2Prefix + 33)	// document.kesMissingFonts
DECLARE_PMID(kScriptInfoIDSpace, kKESGlyphsPropertyScriptElement, kKESOldBand2Prefix + 34)			// text.kesGlyphs (KESGlyphRuns)
DECLARE_PMID(kScriptInfoIDSpace, kKESGlyphSubstitutionsPropertyScriptElement, kKESOldBand2Prefix + 35)	// text.kesGlyphSubstitutions
DECLARE_PMID(kScriptInfoIDSpace, kKESGlyphAccessMethodScriptElement, kKESOldBand2Prefix + 36)		// font.kesGlyphAccess
DECLARE_PMID(kScriptInfoIDSpace, kKESGlyphsOfMethodScriptElement, kKESOldBand2Prefix + 37)			// font.kesGlyphsOf
DECLARE_PMID(kScriptInfoIDSpace, kKESValidateFileMethodScriptElement, kKESOldBand2Prefix + 38)		// app.kesValidateFile (KESValidateFile)

// Initial data format version numbers
#define kKESFirstMajorFormatNumber  RezLong(1)
#define kKESFirstMinorFormatNumber  RezLong(0)

// Data format version numbers for the PluginVersion resource
#define kKESCurrentMajorFormatNumber kKESFirstMajorFormatNumber
#define kKESCurrentMinorFormatNumber kKESFirstMinorFormatNumber

#endif // __KESID_h__
