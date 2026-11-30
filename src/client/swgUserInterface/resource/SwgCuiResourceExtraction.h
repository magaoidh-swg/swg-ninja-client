// SwgCuiResourceExtraction.h -- the harvester page ("/res.HarvesterPage", mediator name "WS_ResourceExtraction"): the harvester's name, extraction rate and its maximum, the hopper
// capacity and condition pies, the selected resource with its icon and efficiency bar, the on / off switch with the two activity strobes, and the buttons that open the hopper
// page ("WS_ResourceExtraction_Hopper") and the change resource page ("WS_ResourceExtraction_SetResource").
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEEXTRACTION_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEEXTRACTION_H

#include "Object.h"   // Watcher<Object> (NetworkId based containers) needs the complete type
#include "CuiMediator.h"
#include "NetworkId.h"
#include "Receiver.h"
#include "UIEventCallback.h"

namespace MessageDispatch { class Callback; }

class ClientInstallationSynchronizedUi;
class SwgCuiResourceExtraction_Hopper;
class SwgCuiResourceExtraction_SetResource;
class UIButton;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiResourceExtraction : public CuiMediator, public UIEventCallback, public MessageDispatch::Receiver
{
public:
    explicit SwgCuiResourceExtraction(UIPage &page);

    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    virtual void OnButtonPressed(UIWidget *context);

    void toggleShowData(bool showData);
    void update();

    // the message handlers (public so a test can feed them directly); the Synchronized ui ones ignore a ui whose owner is not the current harvester
    void onChangeExtractionRate(const ClientInstallationSynchronizedUi &sync);
    void onChangeExtractionRateMax(const ClientInstallationSynchronizedUi &sync);
    void onChangeActive(const ClientInstallationSynchronizedUi &sync);
    void onChangeResourcePool(const ClientInstallationSynchronizedUi &sync);
    void onChangeHopper(const ClientInstallationSynchronizedUi &sync);
    void onChangeHopperMax(const ClientInstallationSynchronizedUi &sync);
    void onUpdateResourcePoolData(const int &data);
    void onChangeCondition(const ClientInstallationSynchronizedUi &sync);
    void onChangeResourcePoolList(const ClientInstallationSynchronizedUi &sync);
    void onDataReady(const ClientInstallationSynchronizedUi &sync);
    void onChangeName();

    void setActive(bool active, bool calledByServer);
    void updateActivateButtons();
    void updateCurrentResourceBar();
    void showHopperPage();

    UIPage *getWindow() const { return m_window; }
    UIButton *getButtonTurnOn() const { return m_buttonTurnOn; }
    UIButton *getButtonTurnOff() const { return m_buttonTurnOff; }
    UIButton *getButtonChangeResource() const { return m_buttonChangeResource; }
    UIButton *getButtonManageHopper() const { return m_buttonManageHopper; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIText *getTextTitleBar() const { return m_textTitleBar; }
    UIText *getTextExtractionRate() const { return m_textExtractionRate; }
    UIText *getTextExtractionRateSpec() const { return m_textExtractionRateSpec; }
    UIText *getTextHopperPercent() const { return m_textHopperPercent; }
    UIText *getCurrentResourceName() const { return m_currentResourceName; }
    UIText *getCurrentResourceEfficiencyText() const { return m_currentResourceEfficiencyText; }
    UIWidget *getDamagePie() const { return m_damagePie; }
    UIWidget *getHopperPie() const { return m_hopperPie; }
    UIWidget *getCurrentResourceBar() const { return m_currentResourceBar; }
    UIWidget *getCurrentResourceBarBack() const { return m_currentResourceBarBack; }
    UIWidget *getCurrentResourceIcon() const { return m_currentResourceIcon; }
    SwgCuiResourceExtraction_Hopper *getHopperMediator() const { return m_mediatorHopper; }
    SwgCuiResourceExtraction_SetResource *getSetResourceMediator() const { return m_mediatorSetResource; }
    bool getHopperActive() const { return m_hopperActive; }
    bool getHarvesterActive() const { return m_harvesterActive; }

protected:
    virtual ~SwgCuiResourceExtraction();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiResourceExtraction(const SwgCuiResourceExtraction &);
    SwgCuiResourceExtraction &operator=(const SwgCuiResourceExtraction &);

    bool isCurrentHarvester(const ClientInstallationSynchronizedUi &sync) const;                // the owner test every handler starts with

    MessageDispatch::Callback *m_extractionCallback;        // +0x94
    UIPage *m_window;                                       // +0x98
    UIButton *m_buttonTurnOn;                               // +0x9c
    UIButton *m_buttonTurnOff;                              // +0xa0
    UIButton *m_buttonChangeResource;                       // +0xa4
    UIButton *m_buttonManageHopper;                         // +0xa8
    UIText *m_textTitleBar;                                 // +0xac
    UIText *m_textExtractionRate;                           // +0xb0
    UIText *m_textExtractionRateSpec;                       // +0xb4
    UIText *m_textHopperPercent;                            // +0xb8
    UIText *m_textIntactPercent;                            // +0xbc
    UIText *m_currentResourceName;                          // +0xc0
    UIWidget *m_currentResourceIcon;                        // +0xc4 (the 3D object list viewer widget)
    UIText *m_currentResourceEfficiencyText;                // +0xc8
    UIPage *m_pageCurrentResourceVolume;                    // +0xcc
    UIWidget *m_damagePie;                                  // +0xd0
    UIWidget *m_hopperPie;                                  // +0xd4
    UIWidget *m_currentResourceBar;                         // +0xd8
    UIWidget *m_currentResourceBarBack;                     // +0xdc
    UIButton *m_buttonOk;                                   // +0xe0
    UIWidget *m_runnerL;                                    // +0xe4
    UIWidget *m_runnerR;                                    // +0xe8
    SwgCuiResourceExtraction_Hopper *m_mediatorHopper;      // +0xec
    SwgCuiResourceExtraction_SetResource *m_mediatorSetResource;   // +0xf0
    bool m_hopperActive;                                    // +0xf4
    bool m_harvesterActive;                                 // +0xf5
};

#endif
