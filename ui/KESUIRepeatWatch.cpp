//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KESUI) - the listeners of the person's recent actions (2026-11-17; app.kesWatchActions and
//  app.kesRecentActions since 2026-12-13): the component every action is given as its kPostNotify while the switch is on, the
//  session's observer of the model half's kKESRepeatChangedMessage (a style a person applied), and the palette manager's
//  service that takes the watch back before the palettes close at quit. Each only passes what it heard to KESUIRepeat.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// Interface includes:
#include "IPaletteMgrService.h"	// PaletteMgrStarted / PaletteMgrAboutToShutdown - the watch taken back before the palettes close
#include "ISubject.h"

// General includes:
#include "CActionComponent.h"
#include "CObserver.h"
#include "CPMUnknown.h"
#include "CServiceProvider.h"
#include "WorkspaceID.h"			// kPaletteMgrService, IID_IPALETTEMGRSERVICE
#include "PersistUtils.h"			// GetClass - which of the two bosses this component is on

// Project includes:
#include "KESID.h"				// IID_IKESREPEATCONTROL (the protocol), kKESRepeatChangedMessage
#include "KESUIID.h"
#include "KESUIRepeat.h"

/** Told after an action's own component has done it (ActionDefs.h: kPostNotify). A post-notification is never asked about
	enabling - the action's own component answers that - so only DoAction is this class's. Nothing may leave it: an
	exception would travel up through InDesign's action handling. */
class KESUIRepeatWatch : public CActionComponent
{
public:
	KESUIRepeatWatch(IPMUnknown* boss) : CActionComponent(boss) {}
	virtual ~KESUIRepeatWatch() {}

	virtual void DoAction(IActiveContext* /*ac*/, ActionID actionID, GSysPoint mousePoint, IPMUnknown* widget)
	{
		try
		{
			// TWO BOSSES, ONE COMPONENT (2026-11-17): on kKESUIRepeatPreWatchBoss this is the action's kPreNotify, called
			//  before its own component - the front document's undo history is read there; on kKESUIRepeatWatchBoss its
			//  kPostNotify, after it.
			if (::GetClass(this) == kKESUIRepeatPreWatchBoss)
			{
				KESUIRepeat::NoteBefore(actionID);
				return;
			}
			// A place given = a context menu's (IActionManager.h: "e.g. context menus"); kInvalidMousePoint = none (PMTypes.h).
			const bool mouseGiven = SysPointH(mousePoint) != SysPointH(kInvalidMousePoint)
								 || SysPointV(mousePoint) != SysPointV(kInvalidMousePoint);
			KESUIRepeat::NoteAction(actionID, widget, mouseGiven);
		}
		catch (...)
		{
		}
	}
};

CREATE_PMINTERFACE(KESUIRepeatWatch, kKESUIRepeatWatchImpl)

/** On the session, under an id of its own (KESUI.fr; a second plug-in may observe the session too). The message carries nothing:
	KESUIRepeat asks the model half what was applied (one source for each fact). */
class KESUIRepeatObserver : public CObserver
{
public:
	explicit KESUIRepeatObserver(IPMUnknown* boss) : CObserver(boss, IID_IKESUIREPEATOBSERVER) {}
	virtual ~KESUIRepeatObserver() {}

	// NOT a widget: KESUIRepeat attaches it (Startup) and detaches it (Shutdown); a stray call must not attach it twice.
	virtual void AutoAttach() {}
	virtual void AutoDetach() {}

	virtual void Update(const ClassID& theChange, ISubject* /*theSubject*/, const PMIID& protocol, void* changedBy)
	{
		try
		{
			if (theChange == kKESRepeatChangedMessage && protocol == IID_IKESREPEATCONTROL)
				KESUIRepeat::NoteStyleChanged();
			// (2026-11-17, the re-check) a document closing: changedBy is its database's address - compared, never followed.
			else if (theChange == kKESRepeatClosingMessage && protocol == IID_IKESREPEATCONTROL)
				KESUIRepeat::NoteDocumentClosing(reinterpret_cast<std::uintptr_t>(changedBy));
			// (2026-11-17) a person cleared the text's overrides with a command of no action (a style panel's button).
			else if (theChange == kKESRepeatClearedMessage && protocol == IID_IKESREPEATCONTROL)
				KESUIRepeat::NoteTextCleared();
		}
		catch (...)
		{
		}
	}
};

CREATE_PMINTERFACE(KESUIRepeatObserver, kKESUIRepeatObserverImpl)

/** Registers kKESUIRepeatPaletteServiceBoss for kPaletteMgrService (2026-12-13; KESUIMainWindow.cpp has the same shape). A UI
	service: main-thread only by its base class's answer, so GetThreadingPolicy is not written. */
class KESUIRepeatPaletteServiceProvider : public CServiceProvider
{
public:
	explicit KESUIRepeatPaletteServiceProvider(IPMUnknown* boss) : CServiceProvider(boss) {}

	virtual ServiceID GetServiceID() { return kPaletteMgrService; }
	virtual bool16 IsDefaultServiceProvider() { return kFalse; }
	virtual InstancePerX GetInstantiationPolicy() { return IK2ServiceProvider::kInstancePerSession; }
	// An internal name, no string-table key.
	virtual void GetName(PMString* pName) { pName->SetCString("KESUIRepeatPaletteService", PMString::kEncodingASCII); }
};

CREATE_PMINTERFACE(KESUIRepeatPaletteServiceProvider, kKESUIRepeatPaletteServiceProviderImpl)

/** Every action's watch taken back just before the palettes close at quit - while the application stands; the UI half's Shutdown
	is too late - and put back when they are laid out again (when app.kesWatchActions is on). */
class KESUIRepeatPaletteService : public CPMUnknown<IPaletteMgrService>
{
public:
	explicit KESUIRepeatPaletteService(IPMUnknown* boss) : CPMUnknown<IPaletteMgrService>(boss) {}

	virtual void PaletteMgrStarted() { KESUIRepeat::PalettesStarted(); }
	virtual void PaletteMgrAboutToShutdown() { KESUIRepeat::PalettesClosing(); }
};

CREATE_PMINTERFACE(KESUIRepeatPaletteService, kKESUIRepeatPaletteServiceImpl)

// End, KESUIRepeatWatch.cpp.
