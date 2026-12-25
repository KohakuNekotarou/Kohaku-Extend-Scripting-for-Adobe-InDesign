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
REGISTER_PMINTERFACE(KESClickControlImpl, kKESClickControlImpl)	// the click events' door for the UI half
REGISTER_PMINTERFACE(KESRepeatControlImpl, kKESRepeatControlImpl)	// the recent actions' model half
REGISTER_PMINTERFACE(KESLogReader, kKESLogReaderImpl)		// the command log, for the UI half's dialog
// A pin's text focus (KESTextFocus.cpp) - a snapshot view interface.
REGISTER_PMINTERFACE(KESTextFocusImpl, kKESTextFocusImpl)
// A kept copy's store: its controller (KESKeep.cpp).
REGISTER_PMINTERFACE(KESKeepStoreController, kKESKeepStoreImpl)
// Caption Setup in the DOM (KESCaptionPrefs.cpp).
REGISTER_PMINTERFACE(KESCaptionPrefsProvider, kKESCaptionPrefsProviderImpl)
REGISTER_PMINTERFACE(KESCaptionLinesProvider, kKESCaptionLinesProviderImpl)
REGISTER_PMINTERFACE(KESCaptionLineScript, kKESCaptionLineScriptImpl)
REGISTER_PMINTERFACE(KESSetCaptionPrefsCmd, kKESSetCaptionPrefsCmdImpl)
// A date text variable's Japanese era calendar (KESDomGaps.cpp).
REGISTER_PMINTERFACE(KESSetEmperorDateCmd, kKESSetEmperorDateCmdImpl)
// A placed Photoshop file's applied layer comp (KESLayerComps.cpp).
REGISTER_PMINTERFACE(KESSetLayerCompCmd, kKESSetLayerCompCmdImpl)
REGISTER_PMINTERFACE(KESSetPathTextEndsCmd, kKESSetPathTextEndsCmdImpl)
// Python as a scripting language (KESPythonLang.cpp): its script manager, its engine, its runner.
REGISTER_PMINTERFACE(KESPythonManager, kKESPythonManagerImpl)
REGISTER_PMINTERFACE(KESPythonEngine, kKESPythonEngineImpl)
REGISTER_PMINTERFACE(KESPythonRunner, kKESPythonRunnerImpl)
// ... and a function of a Python script's as InDesign holds one: IScriptCoreFunctor.
REGISTER_PMINTERFACE(KESPythonFunctor, kKESPythonFunctorImpl)
// A font's measures in the DOM (KESFontMetrics.cpp).
REGISTER_PMINTERFACE(KESFontMetricsProvider, kKESFontMetricsProviderImpl)
// kesAfterTextChange (KESTextEvents.cpp): the document's observer and the edits' recorder.
REGISTER_PMINTERFACE(KESTextEventsObserver, kKESTextEventsObserverImpl)
REGISTER_PMINTERFACE(KESCommandEventsObserver, kKESCommandEventsObserverImpl)	// kesAfterCommand
REGISTER_PMINTERFACE(KESHistoryObserver, kKESHistoryObserverImpl)	// ... its undo and redo
REGISTER_PMINTERFACE(KESCommandJobFunctor, kKESCommandJobFunctorImpl)	// ... and kesOnCommand's jobs
REGISTER_PMINTERFACE(KESTextEditRecorder, kKESTextEditRecorderImpl)
// What InDesign skipped reading an IDML or a snippet (KESImportProblems.cpp): the INX manager's error handler.
REGISTER_PMINTERFACE(KESINXErrorHandler, kKESINXErrorHandlerImpl)
