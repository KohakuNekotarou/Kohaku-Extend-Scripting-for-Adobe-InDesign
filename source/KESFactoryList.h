//========================================================================================
//
//  Kohaku Extend Scripting for Adobe InDesign (KES), the model half: the implementation factory list.
//
//  A line added here re-runs the resource compiler by itself: the project lists this file in the .fr's AdditionalInputs.
//
//========================================================================================
REGISTER_PMINTERFACE(KESStartupShutdown, kKESStartupShutdownImpl)
REGISTER_PMINTERFACE(KESScriptProvider, kKESScriptProviderImpl)
REGISTER_PMINTERFACE(KESCmdWatchImpl, kKESCmdWatchImpl)
REGISTER_PMINTERFACE(KESDocWatchServiceProvider, kKESDocWatchServiceProviderImpl)
REGISTER_PMINTERFACE(KESDocWatchResponder, kKESDocWatchResponderImpl)
REGISTER_PMINTERFACE(KESClickControlImpl, kKESClickControlImpl)	// the click events' door for the UI half (2026-12-11)
REGISTER_PMINTERFACE(KESRepeatControlImpl, kKESRepeatControlImpl)	// Repeat Last Action's model half (2026-11-17)
REGISTER_PMINTERFACE(KESLogReader, kKESLogReaderImpl)		// the command log, for the UI half's dialog (2026-11-08)
// A text_focus mark's text focus (2026-10-28, KESTextFocus.cpp) - a snapshot view interface.
REGISTER_PMINTERFACE(KESTextFocusImpl, kKESTextFocusImpl)
// A keep store's controller (2026-10-28, KESKeep.cpp).
REGISTER_PMINTERFACE(KESKeepStoreController, kKESKeepStoreImpl)
// Caption Setup in the DOM (2026-11-01, KESCaptionPrefs.cpp).
REGISTER_PMINTERFACE(KESCaptionPrefsProvider, kKESCaptionPrefsProviderImpl)
REGISTER_PMINTERFACE(KESCaptionLinesProvider, kKESCaptionLinesProviderImpl)
REGISTER_PMINTERFACE(KESCaptionLineScript, kKESCaptionLineScriptImpl)
REGISTER_PMINTERFACE(KESSetCaptionPrefsCmd, kKESSetCaptionPrefsCmdImpl)
// A date text variable's Japanese era calendar (2026-11-03, KESDomGaps.cpp).
REGISTER_PMINTERFACE(KESSetEmperorDateCmd, kKESSetEmperorDateCmdImpl)
// A placed Photoshop file's applied layer comp (2026-11-08, KESLayerComps.cpp).
REGISTER_PMINTERFACE(KESSetLayerCompCmd, kKESSetLayerCompCmdImpl)
REGISTER_PMINTERFACE(KESSetPathTextEndsCmd, kKESSetPathTextEndsCmdImpl)
// Python as a scripting language (2026-11-13, KESPythonLang.cpp): its script manager, its engine, its runner.
REGISTER_PMINTERFACE(KESPythonManager, kKESPythonManagerImpl)
REGISTER_PMINTERFACE(KESPythonEngine, kKESPythonEngineImpl)
REGISTER_PMINTERFACE(KESPythonRunner, kKESPythonRunnerImpl)
// ... and a function of a Python script's as InDesign holds one (2026-11-14): IScriptCoreFunctor.
REGISTER_PMINTERFACE(KESPythonFunctor, kKESPythonFunctorImpl)
// A font's measures in the DOM (2026-11-01, KESFontMetrics.cpp).
REGISTER_PMINTERFACE(KESFontMetricsProvider, kKESFontMetricsProviderImpl)
// kesAfterTextChange (2026-11-03, KESTextEvents.cpp): the document's observer and the edits' recorder.
REGISTER_PMINTERFACE(KESTextEventsObserver, kKESTextEventsObserverImpl)
REGISTER_PMINTERFACE(KESCommandEventsObserver, kKESCommandEventsObserverImpl)	// kesAfterCommand (2026-11-09)
REGISTER_PMINTERFACE(KESHistoryObserver, kKESHistoryObserverImpl)	// ... its undo and redo (2026-11-16)
REGISTER_PMINTERFACE(KESCommandJobFunctor, kKESCommandJobFunctorImpl)	// ... and kesOnCommand's jobs (2026-11-16)
REGISTER_PMINTERFACE(KESTextEditRecorder, kKESTextEditRecorderImpl)
// What InDesign skipped reading an IDML or a snippet (2026-12-17, KESImportProblems.cpp): the INX manager's error handler.
REGISTER_PMINTERFACE(KESINXErrorHandler, kKESINXErrorHandlerImpl)
