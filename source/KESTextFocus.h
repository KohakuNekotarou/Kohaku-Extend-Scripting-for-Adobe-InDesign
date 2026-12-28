//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - A text_focus MARK'S TEXT FOCUS, OF KES'S OWN CLASS (2026-10-28 - the C++ strengths
//  plan):
//  a focus the person's Undo and Redo put back. Another plug-in's code (2026-10-26), itself another plug-in's code (2026-10-14),
//  copied. InDesign's own focus (kTextFocusBoss) follows typing and deleting but not an Undo or a Redo (measured); a focus
//  whose range is a snapshot VIEW interface, marked dirty before every change and targeting its document's database,
//  follows both (measured in a test plug-in: four Undos and four Redos, a
//  paragraph pasted and undone, a Change All). kKESTextFocusBoss is kTextFocusBoss with IID_ITEXTFOCUS replaced and
//  nothing else - the shape of InDesign's own selection and walker foci. Made by ITextFocusManager::NewFocus(range,
//  kKESTextFocusBoss) - KESTextFoci, which also sets and clears its target database.
//
//  WHY A SCRIPT CANNOT HAVE THIS: a script points at text by its index (or by a Text object that is an index), and every
//   edit before it shifts that; what follows text in the DOM is saved into the document (bookmarks, hyperlink
//   destinations) and dirties it. A focus is in memory only: making one changes nothing and adds no undo step.
//
//  ONE THING IT CANNOT FOLLOW, AND SAYS SO: an Undo or a Redo of a change to its story that it holds no snapshot of - an
//  edit made before the mark was pinned, or its story deleted and brought back. InDesign then calls the view interface's
//  ResetView, and the mark is LOST from then on (IsLost) - its range is where it stopped, never trusted again.
//
//========================================================================================

#ifndef __KESTextFocus_h__
#define __KESTextFocus_h__

class ITextFocus;

namespace KESTextFocus
{
	/** Has this focus met an Undo or a Redo it could not follow (ResetView)? false for a focus of any other class. */
	bool IsLost(const ITextFocus* focus);

	/** A NEW FOCUS IS SETTLED BY AN EMPTY STEP OF UNDO ENDED AFTER IT (2026-12-28, measured). Without one, the step that first
		changes its text can be taken for the step the focus was made in: the snapshot is written, but the Undo of that step calls
		ResetView, not the snapshot - and a pin read LOST of an edit younger than itself (pinned by one run_python, edited by the
		next). A step ended inside the one the focus was made in settles nothing: a run that is one step ends it after itself.
		An empty step leaves nothing on the undo history, and the steps to redo stay.
		Made: a focus was given its target database - call it then. Settle: a run that was one step is over; last false for a
		trial's step, which can stand inside such a run. Nothing when no focus was made since the last one. */
	void Made();
	void Settle(bool last = true);
}

#endif // __KESTextFocus_h__

// End, KESTextFocus.h.
