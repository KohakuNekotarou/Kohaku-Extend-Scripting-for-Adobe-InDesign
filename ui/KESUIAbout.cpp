//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KESUI) - Help > About Plug-ins > Kohaku Plug-Ins > Kohaku Extend Scripting for
//  Adobe InDesign...: the product's name, its version, its copyright and where its licenses are. The one menu item this plug-in
//  has; its words are in KESUI.fr.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// General includes:
#include "CActionComponent.h"
#include "CAlert.h"

// Project includes:
#include "KESUIID.h"

/** Implements IActionComponent: performs the About item. */
class KESUIAboutAction : public CActionComponent
{
public:
	explicit KESUIAboutAction(IPMUnknown* boss) : CActionComponent(boss) {}
	virtual ~KESUIAboutAction() {}

	virtual void DoAction(IActiveContext* /*ac*/, ActionID actionID, GSysPoint /*mousePoint*/, IPMUnknown* /*widget*/)
	{
		if (actionID == kKESUIAboutActionID)
			CAlert::ModalAlert(kKESUIAboutBoxKey, kOKString, kNullString, kNullString, 1, CAlert::eInformationIcon);
	}
};

CREATE_PMINTERFACE(KESUIAboutAction, kKESUIAboutActionImpl)

// End, KESUIAbout.cpp.
