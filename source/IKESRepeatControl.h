//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KES) - the person's recent actions, the model half, for the UI half (2026-11-17; for scripts since
//  2026-12-13 - app.kesWatchActions, app.kesRecentActions, app.kesRepeatAction, kesAfterRecentActionsChange).
//
//  WHAT LIVES ON WHICH SIDE. The UI half watches the actions (menus and actions are UI work),
//   keeps the recent ones and does one again. This half keeps what is the model's: the switch's
//   kept state (the application label kesWatchActions - 2026-12-13; KIDMCPSettings.json's switches before), whether a call of
//   this plug-in's is running on the main thread, the style a person applied - heard where every document's commands are heard,
//   KESCommandEvents - and the event that tells scripts the list changed (KESRecentActions).
//  REACHED LIKE THE OTHER SWITCHES: CreateObject2<IKESRepeatControl>(kKESRepeatControlBoss), UI -> model only. When
//   a style is recorded this half says so on the session's ISubject - kKESRepeatChangedMessage, under this interface's
//   IID as the protocol - and the UI half asks back here; the message carries nothing (one source for each fact). A document
//   closing is said the same way (kKESRepeatClosingMessage, 2026-11-17): changedBy is its IDataBase*, only to compare.
//  APPEND ONLY: the UI half calls these through the vtable. (2026-12-13: the Last
//   Action windows' four - IsRecentOn, SetRecentOn, IsTranslucent, SetTranslucent - taken out with the windows. 2026-12-22: the
//   command log's place, IKIDMCPDialogPlaces.h now. Both halves are built together.).
//
//========================================================================================

#ifndef __IKESRepeatControl_h__
#define __IKESRepeatControl_h__

#include "IPMUnknown.h"
#include "KESID.h"

class IDataBase;
class PMString;

/** The recent actions' switch, the last style a person applied, the list's change. Main thread only. */
class IKESRepeatControl : public IPMUnknown
{
public:
	enum { kDefaultIID = IID_IKESREPEATCONTROL };

	/** Whether the person's actions are watched - app.kesWatchActions, kept from the last session in the application label
		kesWatchActions ("on"; none = off). Read from the label once, then kept here. */
	virtual bool16 IsOn() const = 0;

	/** Turns the watch on or off and keeps the choice in the label (off takes the label away).
		@param on IN the new state.
		@param report OUT why the choice could not be kept, or empty.
		@return kTrue when it was kept. The state turns whatever the label says. */
	virtual bool16 SetOn(bool16 on, PMString& report) = 0;

	/** Whether a call of this plug-in's own runs on the main thread now: what it fires then is not the person's. This edition
		has no such call - always false. */
	virtual bool16 CallOnMainThread() const = 0;

	/** Goes up by one each time a style a person applied is recorded (0 = none yet). */
	virtual uint32 StyleSeq() const = 0;

	/** The last style a person applied: its document, its UID and its kind (0 paragraph, 1 character, 2 object, 3 table,
		4 cell) - or, since 2026-11-17, the last condition a person applied to text: 5 added to the text's conditions, 6 alone
		(the others removed - an Alt+click); style is then the condition's UID. The document may have closed since - db is an
		address to compare with, not to follow, until the caller finds it among the open documents.
		@return kFalse when none has been recorded. */
	virtual bool16 LastStyle(IDataBase*& db, UID& style, int32& styleKind) const = 0;

	// ---- appended 2026-11-17 (a style panel's Clear Overrides button, heard from its commands)

	/** Goes up by one each time a person's clear of the text's overrides is heard (kClearTextAttrCmdBoss, outermost - a style
		panel's Clear Overrides button runs it with no action); said by kKESRepeatClearedMessage. */
	virtual uint32 ClearSeq() const = 0;

	/** That clear's strand: 1 paragraph, 2 character (KESUIRepeatRules::kClearsParagraph / kClearsCharacter), 0 none. */
	virtual int32 LastClearStrand() const = 0;

	// ---- appended 2026-12-13 (the recent actions for scripts)

	/** The recent ones changed - a record taken in, one done again moved to the top, a document's styles gone, emptied by the
		switch: the event kesAfterRecentActionsChange booked for the next idle (KESRecentActions - one telling however many
		changes come before it). Not for whether a row can be done now. */
	virtual void RecentChanged() = 0;
};

#endif // __IKESRepeatControl_h__
