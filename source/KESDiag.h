//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - TEST-BUILD TRACING AND FAULT SWITCHES, for its two halves and for Kohaku MCP
//  for Adobe InDesign's two, which compile this file too (the KIDMCP... files and the suites named below are that plug-in's).
//
//  OFF unless the build defines KIDMCP_DIAG, which the public source never does. In a build without it every KIDMCP_DIAG_LOG
//  compiles to nothing - its arguments are not evaluated either - and KIDMCP_DIAG_FAULT is the constant false, its argument
//  dropped with it: the shipping .pln holds no call, no format string, no file name and no switch's name (the suite "diag"
//  reads both .pln files for "kidmcp-diag"). Anything a trace needs that the product does not goes inside #ifdef KIDMCP_DIAG
//  with it.
//  A TEST BUILD RUNS IN A PERSON'S OWN INDESIGN as the product does: what is written here is as safe as product code - a trace
//  reads nothing that may be gone, and decides nothing.
//
//  KIDMCP_DIAG_LOG(fmt, ...) - one line to %TEMP%\kidmcp-diag.txt, led by the time in milliseconds. Opened and closed per
//  line, so a crash right after it still leaves the line on disk. One writer at a time in this half (a mutex); the other
//  half's write meeting it is tried again a few times before the line goes.
//
//  KIDMCP_DIAG_FAULT("name") - true while the file %TEMP%\kidmcp-diag-fault-<name> exists. A test creates it and deletes it
//  again, so a test build can reach a state the product only gets into after something ELSE has failed. Asked at each call,
//  so a switch takes effect at once. KESDiagFaultText reads the file's first line, for a switch that carries a value.
//  The switches in use (one line here for each one added):
//    inx-export-fail  KIDMCPInxSnapshot::Take answers that the document could not be exported: every comparison that reads
//                     a document's INX (verify's inventory, the kept states, the settings, task start and task_diff) says it
//                     could not compare - never "nothing changed" (the suite "diag").
//    outside          read ONCE as InDesign starts (KIDMCPOutside::Startup): a script that came from outside InDesign is not held
//                     back in that run - the regression's own scripts call Windows through ctypes (the suites "python",
//                     "pythonidle").
//    plugcfg-path     (a value: a full path) KESPlugInManager reads that file in place of InDesign's PluginConfig.txt - the
//                     suite "plugins-manage" reads a copy it wrote, never the person's file.
//    task-start-take  KESTaskSource::Take fails after the task start before it was let go: a task start that cannot be taken
//                     leaves none held (the suite "diag").
//    low-memory       KESTaskSource::MemoryToSpare says this PC has 100 MB free: what a comparison read is not kept, and a task
//                     start is taken all the same (the suite "diag").
//    stack-of-command (a value: a command's ClassID in hex, 1632d) KESCmdWatch writes to the trace the stack each run of that
//                     command arrives on, and whether a Quiet scope stood - who has InDesign run it, when no file names it.
//    task-copy-on     KIDMCPTaskCopy: Save a Copy at Each Task Start is on while it exists, whatever the person chose - the suite
//                     "taskcopy" measures the copies without ever turning the person's switch.
//    task-copy-keep-3 (and -keep-1) KIDMCPTaskCopy: three copies of a document (one) are kept while it exists, not the number the person's setting
//                     gives (the suite "taskcopy").
//    helpers-in-temp  KIDMCPHelpers: the helpers and their list are in %TEMP%\kidmcp-regress-helpers while it exists, not in
//                     the person's Scripts Panel folder - the suite "helpers" keeps, changes and removes only its own.
//    helpers-limit-3  KIDMCPHelpers: three helpers in use at most while it exists, where there may be fifty (the suite "helpers").
//    write-replace-moved  KESWriteSafely's replacement fails as Windows' ERROR_UNABLE_TO_MOVE_REPLACEMENT_2 does - the file
//                     replaced moved aside, the new one not in - so the new one is moved in after it (the suite "imageexport").
//    write-move-in-fails  ...and that move is refused too, so the file replaced is put back (the suite "imageexport").
//    write-put-back-fails ...and putting it back is refused too: the file replaced is left beside it, and the answer names it
//                     (.kes-old) - the suite "imageexport".
//    task-start-not-noted  KIDMCPTaskGate::NoteAppeared leaves a document a call brought unnoted: its start is not taken, and the
//                     call's end names it as a leak nothing said ("TASK START LEAK (fault switch)") - the suite "taskflow".
//    no-sole-run      KESAllValues' Reader reads a story's sole run of text as before SoleRun: every value asked of
//                     the run - the same document read both ways in one InDesign, for a timing and a comparison beside each other.
//    no-same-formatting  the same for its Format: every text is asked its formatting, met before or not.
//    window-place-fails  KESUIMainWindow::SetBounds answers that InDesign's window did not stand at the box after it was
//                     placed there: the window is put back as it was, its box and its state, and the setting is refused in
//                     words (the suite "appwindow").
//    look-from-start  run_python / run_extendscript look=true renders its "before" from the task start's clone of the document
//                     in front (KIDMCPMcpScript.cpp's TakeLook), not from the document before the script - a probe: do a
//                     clone's pages render as the document's own do.
//    look-144         look=true renders at 144 dpi where it renders at 36 (LookDpi) - what a page costs there, and whether a
//                     clone and its document still read alike (at 36 a page once on screen with an effect on it does not).
//    overset-uncomposed  KIDMCPPageWatch reads a story for overset text without composing it first: text just put into a frame that
//                     holds it is said to overflow (the suite "pagewatch" - its case is shown to see that).
//    between-check    a comparison that left what was not reached unread is made again with every value read, and what the two
//                     say apart is traced: BETWEEN CHECK (KESBetween.cpp). Slow; the answer is the first one's.
//    no-call-report   run_python / run_extendscript make no report of the call while it exists: no value is read in front of a
//                     command, nothing is listed behind the script, and every answer - ping's too - says NOT VERIFIED. What the
//                     report's own reads do to a document is measured against it, and a crash of the report's is told from
//                     one of the script's (the suite "quiet"). A shipping build always reports.
//  And the trace's lines: MAIN begin / end <method> <tool> - every request the main thread takes, how long and how big;
//  FAULT <name> where a switch was acted on; REPEAT ... - the UI half's Repeat windows (KESUIRepeat.cpp).
//
//========================================================================================

#ifndef __KESDiag_h__
#define __KESDiag_h__


#define KIDMCP_DIAG_LOG(...) ((void)0)
#define KIDMCP_DIAG_FAULT(name) false


#endif // __KESDiag_h__

// End, KESDiag.h.
