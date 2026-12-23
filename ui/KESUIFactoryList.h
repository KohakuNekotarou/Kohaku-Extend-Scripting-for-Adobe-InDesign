//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (KES), the UI half: the implementation factory list.
//
//  A line added here re-runs the resource compiler by itself: the project lists this file in the .fr's AdditionalInputs.
//
//========================================================================================
REGISTER_PMINTERFACE(KESUIStartupShutdown, kKESUIStartupShutdownImpl)
REGISTER_PMINTERFACE(KESUIUiReader, kKESUIUiReaderImpl)
REGISTER_PMINTERFACE(KESUIAboutAction, kKESUIAboutActionImpl)		// Help > About Plug-ins (2026-12-23, KESUIAbout.cpp)
// The click events' watcher (2026-12-11, KESUIClicks.cpp) - its own startup service.
REGISTER_PMINTERFACE(KESUIClickWatch, kKESUIClickWatchImpl)
REGISTER_PMINTERFACE(KESUIClickStartup, kKESUIClickStartupImpl)
// InDesign's own window (2026-12-11, KESUIMainWindow.cpp) - its place over a restart.
REGISTER_PMINTERFACE(KESUIMainWindowServiceProvider, kKESUIMainWindowServiceProviderImpl)
REGISTER_PMINTERFACE(KESUIMainWindowService, kKESUIMainWindowServiceImpl)
REGISTER_PMINTERFACE(KESUIMainWindowStartup, kKESUIMainWindowStartupImpl)
REGISTER_PMINTERFACE(KESUIRepeatWatch, kKESUIRepeatWatchImpl)		// the person's recent actions (2026-11-17): every action's post-notify
REGISTER_PMINTERFACE(KESUIRepeatPaletteServiceProvider, kKESUIRepeatPaletteServiceProviderImpl)	// ...the watch taken back before the palettes close (2026-12-13)
REGISTER_PMINTERFACE(KESUIRepeatPaletteService, kKESUIRepeatPaletteServiceImpl)
REGISTER_PMINTERFACE(KESUIRepeatObserver, kKESUIRepeatObserverImpl)	// ...and the session's observer of a style applied
