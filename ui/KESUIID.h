//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (KES): the UI half's IDs.
//
//  This half reads InDesign's user interface for the script names of the model half, hears clicks and actions, and keeps the
//  place of InDesign's own window. All a person sees of it is one item under Help > About Plug-ins (KESUIAbout.cpp).
//  Numbers: kKESPrefix + 128 to + 255 (KESDoorID.h).
//
//========================================================================================

#ifndef __KESUIID_h__
#define __KESUIID_h__

#include "SDKDef.h"
#include "KESBoundaryID.h"

// ClassIDs:
/** The UI half's startup/shutdown service (KESUIStartupShutdown.cpp): the menu-bar observer.
	kLazyStartupShutdownProviderImpl, NOT the main-thread one the model half uses - see the
	 comment at the top of that file for why the two halves differ. */
DECLARE_PMID(kClassIDSpace, kKESUIStartupShutdownBoss, kKESPrefix + 128)
// Repeat Last Action (2026-11-17): the component told after EVERY action is done - registered at run time as each action's
// kPostNotify while Show Last Action on Menu Bar is on (KESUIRepeat.cpp).
DECLARE_PMID(kClassIDSpace, kKESUIRepeatWatchBoss, kKESPrefix + 129)
// (2026-11-17) The same component given to every watched action as its kPreNotify: the front document's undo history read
//  before the action, so only an action that changed the document is recorded.
DECLARE_PMID(kClassIDSpace, kKESUIRepeatPreWatchBoss, kKESPrefix + 130)
// The click events' watcher (2026-12-11, KESUIClicks.cpp): an IEventWatcher of the application's event dispatcher that is its
//  own startup service - this half has no other.
DECLARE_PMID(kClassIDSpace, kKESUIClickWatchBoss, kKESPrefix + 131)
// InDesign's own window (2026-12-11, KESUIMainWindow.cpp): the palette manager's service - the window's place written at the
//  quit and put back at the start - and a lazy startup service for a window not shown yet at the palette manager's start.
DECLARE_PMID(kClassIDSpace, kKESUIMainWindowServiceBoss, kKESPrefix + 132)
DECLARE_PMID(kClassIDSpace, kKESUIMainWindowStartupBoss, kKESPrefix + 133)
// (2026-12-13, KESUIRepeatWatch.cpp) The recent actions' palette manager service: every action's watch taken back before the
//  palettes close at quit, and put back when they are laid out again.
DECLARE_PMID(kClassIDSpace, kKESUIRepeatPaletteServiceBoss, kKESPrefix + 134)
// The About item's action component (2026-12-23, KESUIAbout.cpp).
DECLARE_PMID(kClassIDSpace, kKESUIAboutActionBoss, kKESPrefix + 135)
// next free ClassID: kKESPrefix + 136 (to + 255)

// InterfaceIDs:
// Repeat Last Action (2026-11-17): the session's observer that hears the model half's kKESRepeatChangedMessage (a style a
// person applied) - an id of its own, as the menu-bar observer's.
DECLARE_PMID(kInterfaceIDSpace, IID_IKESUIREPEATOBSERVER, kKESPrefix + 128)
// next free InterfaceID: kKESPrefix + 129 (to + 255)

// ImplementationIDs:
DECLARE_PMID(kImplementationIDSpace, kKESUIStartupShutdownImpl, kKESPrefix + 128)
/** InDesign's own user interface for the kes names - the front layout view, panels by name, the Book, Pages and Links
	panels, the shortcuts (IKESUiReader.h, 2026-10-24). Added to kSessionBoss by KESUI.fr. KESUIUiReader.cpp */
DECLARE_PMID(kImplementationIDSpace, kKESUIUiReaderImpl, kKESPrefix + 129)
// Repeat Last Action (2026-11-17, KESUIRepeatWatch.cpp): the post-notify IActionComponent, and the session's observer.
DECLARE_PMID(kImplementationIDSpace, kKESUIRepeatWatchImpl, kKESPrefix + 130)
DECLARE_PMID(kImplementationIDSpace, kKESUIRepeatObserverImpl, kKESPrefix + 131)
DECLARE_PMID(kImplementationIDSpace, kKESUIClickWatchImpl, kKESPrefix + 132)		// IEventWatcher: KESUIClicks.cpp (2026-12-11)
DECLARE_PMID(kImplementationIDSpace, kKESUIClickStartupImpl, kKESPrefix + 133)		// IStartupShutdownService: the same file
DECLARE_PMID(kImplementationIDSpace, kKESUIMainWindowServiceProviderImpl, kKESPrefix + 134)	// IK2ServiceProvider: KESUIMainWindow.cpp (2026-12-11)
DECLARE_PMID(kImplementationIDSpace, kKESUIMainWindowServiceImpl, kKESPrefix + 135)		// IPaletteMgrService: the same file
DECLARE_PMID(kImplementationIDSpace, kKESUIMainWindowStartupImpl, kKESPrefix + 136)		// IStartupShutdownService: the same file
// (2026-12-13, KESUIRepeatWatch.cpp) ...and its provider and its service.
DECLARE_PMID(kImplementationIDSpace, kKESUIRepeatPaletteServiceProviderImpl, kKESPrefix + 137)
DECLARE_PMID(kImplementationIDSpace, kKESUIRepeatPaletteServiceImpl, kKESPrefix + 138)
DECLARE_PMID(kImplementationIDSpace, kKESUIAboutActionImpl, kKESPrefix + 139)		// IActionComponent: KESUIAbout.cpp (2026-12-23)
// next free ImplementationID: kKESPrefix + 140 (to + 255)

// ActionIDs:
DECLARE_PMID(kActionIDSpace, kKESUIAboutActionID, kKESPrefix + 128)
// next free ActionID: kKESPrefix + 129 (to + 255)

// Help > About Plug-ins:
/** The company's sub-menu, one for every plug-in of KohakuNekotarou's. A string-table KEY: each plug-in's table gives it the same
	words, "Kohaku Plug-Ins", or which of them the menu shows is undefined. */
#define kKESCompanyKey				"KohakuNekotarou"
#define kKESStringPrefix			SDK_DEF_STRINGIZE(kKESPrefixNumber)		// a string key is one application's: the band's number before it
#define kKESUIAboutMenuPath			kSDKDefStandardAboutMenuPath kKESCompanyKey
#define kKESUIAboutMenuPosition		kSDKDefAlphabeticPosition
#define kKESUIAboutMenuKey			kKESStringPrefix "kKESUIAboutMenuKey"
#define kKESUIAboutBoxKey			kKESStringPrefix "kKESUIAboutBoxKey"
#define kKESUIAboutSiteButtonKey	kKESStringPrefix "kKESUIAboutSiteButtonKey"		// "Website", the box's second button

// Data format version numbers for the PluginVersion resource
#define kKESUIFirstMajorFormatNumber  RezLong(1)
#define kKESUIFirstMinorFormatNumber  RezLong(0)
#define kKESUICurrentMajorFormatNumber kKESUIFirstMajorFormatNumber
#define kKESUICurrentMinorFormatNumber kKESUIFirstMinorFormatNumber

#endif // __KESUIID_h__
