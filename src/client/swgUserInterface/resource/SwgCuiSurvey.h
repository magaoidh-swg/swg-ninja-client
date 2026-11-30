// SwgCuiSurvey.h -- the survey window ("/Res.Surveying"): the resource tree of the survey tool, the Survey and Get Sample buttons, the map of the surveyed area with one icon per
// measured point (the concentration as a percentage, coloured from cyan to red) and the "here" marker of the player.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUISURVEY_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUISURVEY_H

#include "Object.h"   // Watcher<Object> (NetworkId based containers) needs the complete type
#include "CommerceTypes.h"
#include "CuiMediator.h"
#include "NetworkId.h"
#include "Receiver.h"
#include "UIEventCallback.h"
#include "UINotification.h"
#include "Unicode.h"
#include "Vector.h"

#include <map>
#include <utility>
#include <vector>

class ClientProceduralTerrainAppearance;
class CuiWidgetGroundRadar;
class ResourceListForSurveyMessage;
class ResourceTreeFace;
class SurveyMessage;
class UIButton;
class UIDataSourceContainer;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiSurvey : public CuiMediator, public UIEventCallback, public UINotification, public MessageDispatch::Receiver
{
public:
    explicit SwgCuiSurvey(UIPage &page);
    static SwgCuiSurvey *createInto(UIPage &parent);                                                 // a copy of "/Res.Surveying" below the parent

    virtual bool close();
    virtual void update(float deltaTimeSecs);
    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnGenericSelectionChanged(UIWidget *context);
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, Code notificationCode);   // empty (UINotification vtable)
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);  // empty (Receiver vtable)

    void setResourceData(const ResourceListForSurveyMessage &message);
    void setSurveyData(const SurveyMessage &message);
    void updateMap(ClientProceduralTerrainAppearance *terrain);

    NetworkId getResourceAtPosition(int index) const;
    UIWidget *getResourceIconAtPosition(int index) const;
    bool hasSurvey() const { return m_hasSurvey; }
    int getNumResources() const { return static_cast<int>(m_resources.size()); }

    // the pure geometry (public so the differential test can compare it with the machine code)
    static int getRange(const std::vector<NetSurveyDataItem> &data);
    static Vector getDataCenterPoint(const std::vector<NetSurveyDataItem> &data);
    static std::pair<float, float> getDataEfficiencyRange(const std::vector<NetSurveyDataItem> &data);
    UIPoint convertMapSpacePointToUIPoint(const Vector &worldLoc) const;
    // the arithmetic of the two conversions on explicit state (range +0xe4, survey location +0xd4 / +0x108 / +0x110 and the map size +0xd4 / +0xd8)
    static UIPoint mapSpaceToUI(int range, const Vector &surveyLoc, int mapWidth, int mapHeight, const Vector &worldLoc);
    static Vector uiToMapSpace(int range, const Vector &surveyLoc, int mapWidth, int mapHeight, const UIPoint &uiLoc);
    Vector convertUIPointToMapSpace(const UIPoint &uiLoc) const;

    void addSurveyIcon(const NetSurveyDataItem &item, float efficiency);
    void clearPoints();
    void setHere();

    // accessors for the tests
    UIText *getResourceTypeText() const { return m_resourceType; }
    UIButton *getSurveyButton() const { return m_surveyButton; }
    UIButton *getGetSampleButton() const { return m_getCoreSampleButton; }
    UIPage *getMapBack() const { return m_mapBack; }
    UIPage *getHereIcon() const { return m_hereIcon; }
    UIText *getRangeText() const { return m_rangeText; }
    UIWidget *getResourceTree() const { return m_resourceTree; }
    UIWidget *getViewer() const { return m_viewer; }
    CuiWidgetGroundRadar *getGroundMap() const { return m_groundMap; }
    const NetworkId &getSurveyTool() const { return m_surveyTool; }
    const Unicode::String &getResourceName() const { return m_resourceName; }
    int getRangeMeters() const { return m_range; }
    float getMinEfficiency() const { return m_minEfficiency; }
    float getMaxEfficiency() const { return m_maxEfficiency; }
    const Vector &getSurveyLocation() const { return m_surveyLoc; }
    bool isMapDirty() const { return m_mapDirty; }
    int getLastMapUpdate() const { return m_lastMapUpdate; }
    const std::vector<UIPage *> &getIcons() const { return m_icons; }
    int getMapWidth() const { return m_mapWidth; }
    int getMapHeight() const { return m_mapHeight; }

protected:
    virtual ~SwgCuiSurvey();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSurvey(const SwgCuiSurvey &);
    SwgCuiSurvey &operator=(const SwgCuiSurvey &);

    ResourceTreeFace *treeFace() const;
    mutable ResourceTreeFace *m_treeFaceAdapter;             // the face of the real UITreeView (made on first use)

    UIText *m_resourceType;                                  // +0x98
    UIButton *m_surveyButton;                                // +0x9c
    UIButton *m_getCoreSampleButton;                         // +0xa0
    int m_lastMapUpdate;                                     // +0xa4
    bool m_mapDirty;                                         // +0xa8
    NetworkId m_surveyTool;                                  // +0xb0
    Unicode::String m_resourceName;                          // +0xb8
    UIPage *m_mapBack;                                       // +0xc4
    UIPage *m_sampleIcon;                                    // +0xc8
    UIPage *m_hereIcon;                                      // +0xcc
    UIText *m_rangeText;                                     // +0xd0
    int m_mapWidth;                                          // +0xd4
    int m_mapHeight;                                         // +0xd8
    float m_minEfficiency;                                   // +0xdc
    float m_maxEfficiency;                                   // +0xe0
    int m_range;                                             // +0xe4
    bool m_hasSurvey;                                        // +0xe8
    UIWidget *m_resourceTree;                                // +0xf0
    UIWidget *m_viewer;                                      // +0xf4 (the 3D object list viewer widget)
    std::vector<NetworkId> m_resources;                      // +0xf8
    CuiWidgetGroundRadar *m_groundMap;                       // +0x104
    Vector m_surveyLoc;                                      // +0x108
    std::vector<UIWidget *> m_resourceIcons;                 // +0x114 (never filled)
    std::vector<UIPage *> m_icons;                           // +0x120
    std::map<Unicode::String, UIDataSourceContainer *> m_resourceTreeMapping;   // +0x12c
};

#endif
