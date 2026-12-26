//========================================================================================
//
//  KESXRefPause.h
//
//  InDesign's own check of a document's cross-references (the idle task IID_IXREFSTATUSDETECTIDLETASK of each document) waits while a
//  script of this plug-in's language runs, and is due again when the script has ended.
//
//  WHY: the check opens the document a cross-reference goes to when that one is closed, and closes it again - once for each
//  cross-reference (measured: 50 of them, B opened 50 times) - and marks the document it checked as changed. A runner lets the idle
//  tasks run between a script's requests (KESPythonLang's Tick), so a script that saved and closed a book's chapters one after another
//  had chapters it had saved changed again behind it, waited for all that opening, and once ended InDesign: the check ran a command on
//  a document that was gone (a pure virtual call under HYPERLINKS.RPLN). The other documents' hyperlinks keep the address of a
//  document's database after it has closed (measured).
//
//  Nothing is lost by the wait: the check is InDesign's own bookkeeping, and is done in the idle time after the script, for the
//  documents still open. Main thread.
//
//========================================================================================

#ifndef __KESXRefPause_h__
#define __KESXRefPause_h__

namespace KESXRefPause
{
	/** A script's run. The checks held back meanwhile are put back as the outermost one ends. */
	class Run
	{
	public:
		Run();
		~Run();
	private:
		Run(const Run&);
		Run& operator=(const Run&);
	};

	/** Before the idle tasks are let run inside a script: each open document's check that is waiting to run is taken off the idle task
		manager. Nothing outside a Run. */
	void Hold();
}

#endif // __KESXRefPause_h__

// End, KESXRefPause.h.
