//========================================================================================
//
//  Owner: KohakuNekotarou
//
//  Kohaku Extend Scripting for Adobe InDesign (KESUI) - Help > About Plug-ins > Kohaku Plug-Ins > Kohaku Extend Scripting for
//  Adobe InDesign...: the product's name, its version, its copyright and where its licenses are, and a button that opens its
//  page. The one menu item this plug-in has; its words are in KESUI.fr.
//
//========================================================================================

#include "VCPlugInHeaders.h"

// General includes:
#include "CActionComponent.h"
#include "CAlert.h"
#include "PMString.h"

// Project includes:
#include "KESUIID.h"

// InDesign's own way to open a page in the person's browser. URLUtils.h declares it in a namespace URLUtils, but the name Public.lib
// exports is GoToURLUtils::GoToURL (including the header compiles, then fails to link): declared here as the binary has it.
namespace GoToURLUtils
{
	PUBLIC_DECL void GoToURL(const PMString& goToURL, bool16 isAGoURL);
}

/** Implements IActionComponent: performs the About item. */
class KESUIAboutAction : public CActionComponent
{
public:
	explicit KESUIAboutAction(IPMUnknown* boss) : CActionComponent(boss) {}
	virtual ~KESUIAboutAction() {}

	virtual void DoAction(IActiveContext* /*ac*/, ActionID actionID, GSysPoint /*mousePoint*/, IPMUnknown* /*widget*/)
	{
		if (actionID != kKESUIAboutActionID)
			return;
		// Website before OK: Escape answers as the LAST button, whatever the default is, and must only close.
		const int16 pressed = CAlert::ModalAlert(kKESUIAboutBoxKey, kKESUIAboutSiteButtonKey, kOKString, kNullString, 2, CAlert::eInformationIcon);
		if (pressed == 1)		// Website: where the plug-in is published
		{
			PMString url(kKESMissingPluginURLValue);
			url.SetTranslatable(kFalse);
			GoToURLUtils::GoToURL(url, kFalse);		// kFalse: not one of Adobe's go.adobe.com short links
		}
	}
};

CREATE_PMINTERFACE(KESUIAboutAction, kKESUIAboutActionImpl)

// End, KESUIAbout.cpp.
