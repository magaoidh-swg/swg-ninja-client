// SwgCuiSurvey.cpp -- see SwgCuiSurvey.h.
#include "SwgCuiSurvey.h"

#include "ClientCommandQueue.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsDialogs.h"
#include "CuiSurveyManager.h"
#include "CuiSystemMessageManager.h"
#include "CuiWidgetGroundRadar.h"
#include "CraftTreeViewAdapter.h"
#include "CraftWidgets.h"
#include "Fatal.h"
#include "Game.h"
#include "Graphics.h"
#include "ResourceClassObject.h"
#include "ResourceIconManager.h"
#include "ResourceViewer.h"
#include "ResourceWidgets.h"
#include "ResourceTypeManager.h"
#include "SurveyConsentMessages.h"
#include "SwgCuiResourceHost.h"
#include "UIButton.h"
#include "UILowerString.h"
#include "UIDataSourceContainer.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace
{
    const float c_thresholdMin = 0.1f;
    const float c_mapBuffer = 1.333333f;
    const float c_pi = 3.1415927f;

    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    const UILowerString &propText() { static const UILowerString s_name("Text"); return s_name; }
    const UILowerString &propSelectable() { static const UILowerString s_name("Selectable"); return s_name; }
    const UILowerString &propColorIndex() { static const UILowerString s_name("ColorIndex"); return s_name; }
}

SwgCuiSurvey::SwgCuiSurvey(UIPage &page)
: CuiMediator("SwgCuiSurvey", page),
  UIEventCallback(),
  UINotification(),
  MessageDispatch::Receiver(),
  m_resourceType(nullptr),
  m_surveyButton(nullptr),
  m_getCoreSampleButton(nullptr),
  m_lastMapUpdate(0),
  m_mapDirty(false),
  m_surveyTool(),
  m_resourceName(),
  m_mapBack(nullptr),
  m_sampleIcon(nullptr),
  m_hereIcon(nullptr),
  m_rangeText(nullptr),
  m_mapWidth(0),
  m_mapHeight(0),
  m_minEfficiency(0.0f),
  m_maxEfficiency(0.0f),
  m_range(0),
  m_hasSurvey(false),
  m_resourceTree(nullptr),
  m_viewer(nullptr),
  m_resources(),
  m_groundMap(nullptr),
  m_surveyLoc(0.0f, 0.0f, 0.0f),
  m_resourceIcons(),
  m_icons(),
  m_resourceTreeMapping(),
  m_treeFaceAdapter(nullptr)
{
    setState(MS_closeable);
    setState(MS_closeDeactivates);
    removeState(MS_iconifiable);

    getCodeDataObject(TUIText, m_resourceType, "resourcetype", false);
    getCodeDataObject(TUIButton, m_surveyButton, "buttonSurvey", false);
    getCodeDataObject(TUIButton, m_getCoreSampleButton, "buttonGetSample", false);
    m_resourceTree = ResourceWidgets::findWidgetOfClass(*this, TUITreeView, "TreeView", "resourcetree", false);
    if (ResourceTreeFace *const tree = treeFace())
        tree->clearData();

    getCodeDataObject(TUIWidget, m_viewer, "viewer", false);
    ResourceViewer::Face *const iconViewer = ResourceViewer::face(m_viewer);                 // the original casts without a test
    if (!iconViewer)
        Fatal("Unable to find CodeData object 'viewer' (a 3D object list viewer) from '%s'", getPage().GetFullPath().c_str());
    m_viewer->SetDragable(false);
    m_viewer->SetContextCapable(false, false);
    iconViewer->setRotateSpeed(0.0f);

    getCodeDataObject(TUIPage, m_mapBack, "mapback", false);
    m_mapWidth = m_mapBack->GetWidth();                                               // +0x34
    m_mapHeight = m_mapBack->GetHeight();                                             // +0x38
    getCodeDataObject(TUIPage, m_sampleIcon, "sampleIcon", false);
    getCodeDataObject(TUIPage, m_hereIcon, "hereIcon", false);
    getCodeDataObject(TUIText, m_rangeText, "textRange", false);

    UIWidget *mapWidget = nullptr;
    getCodeDataObject(TUIWidget, mapWidget, "map", false);
    m_groundMap = dynamic_cast<CuiWidgetGroundRadar *>(mapWidget);
    if (!m_groundMap)
        Fatal("Unable to find CodeData object 'map' (a CuiWidgetGroundRadar) from '%s'", getPage().GetFullPath().c_str());
    m_groundMap->setClipToCircle(false);

    clearText(*m_rangeText);
    setIsUpdating(true);
}

SwgCuiSurvey::~SwgCuiSurvey()
{
    m_groundMap = nullptr;
    m_mapBack = nullptr;
    m_resourceTree = nullptr;
    delete m_treeFaceAdapter;
    m_treeFaceAdapter = nullptr;
    for (std::vector<UIWidget *>::iterator it = m_resourceIcons.begin(); it != m_resourceIcons.end(); ++it)
    {
        if (*it)
            (*it)->Detach(nullptr);                                                   // vtable +0x14
    }
    m_resourceIcons.clear();
    m_icons.clear();
    m_resourceTreeMapping.clear();
}

SwgCuiSurvey *SwgCuiSurvey::createInto(UIPage &parent)
{
    UIPage *const dupe = CuiMediatorFactory::duplicateInto(parent, "/Res.Surveying");
    if (!dupe)
        return nullptr;
    return new SwgCuiSurvey(*dupe);
}

namespace
{
    // the survey's face of the real UITreeView: the draft page's calls plus ClearData and RemoveRowSelection
    class SurveyTreeFace : public UITreeViewFace<ResourceTreeFace>
    {
    public:
        explicit SurveyTreeFace(UITreeView &tree) : UITreeViewFace<ResourceTreeFace>(tree) {}
        virtual void clearData() { m_tree.ClearData(); }
        virtual void removeRowSelection(int row) { m_tree.RemoveRowSelection(row); }
    };
}

ResourceTreeFace *SwgCuiSurvey::treeFace() const
{
    ResourceTreeFace *face = dynamic_cast<ResourceTreeFace *>(m_resourceTree);
    if (!face && m_resourceTree && m_resourceTree->IsA(TUITreeView))
    {
        if (!m_treeFaceAdapter)
            m_treeFaceAdapter = new SurveyTreeFace(*static_cast<UITreeView *>(m_resourceTree));
        face = m_treeFaceAdapter;
    }
    if (!face)
        SwgCuiResourceHost::unimplemented("SwgCuiSurvey: the resource tree is not a UITreeView");
    return face;
}

void SwgCuiSurvey::performActivate()
{
    CuiManager::requestPointer(true);
    m_surveyButton->AddCallback(this);
    m_getCoreSampleButton->AddCallback(this);
    m_mapBack->AddCallback(this);
    m_resourceTree->AddCallback(this);
}

void SwgCuiSurvey::performDeactivate()
{
    m_resourceTree->RemoveCallback(this);
    m_mapBack->RemoveCallback(this);
    CuiManager::requestPointer(false);
    m_surveyButton->RemoveCallback(this);
    m_getCoreSampleButton->RemoveCallback(this);
}

bool SwgCuiSurvey::close()
{
    deactivate();
    return true;
}

void SwgCuiSurvey::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);
    if (hasSurvey() && Game::getPlayer())
        setHere();
}

void SwgCuiSurvey::Notify(UINotificationServer *, UIBaseObject *, Code)
{
}

void SwgCuiSurvey::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &)
{
}

bool SwgCuiSurvey::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (msg.Type == UIMessage::LeftMouseDoubleClick && context == m_resourceTree)
        m_surveyButton->Press();
    return true;
}

void SwgCuiSurvey::OnButtonPressed(UIWidget *context)
{
    if (context == m_surveyButton)
    {
        if (m_resourceName.empty())
        {
            CuiMessageBox::createInfoBox(CuiStringIdsDialogs::survey_select_resource().localize(), nullptr, true);
            return;
        }
        clearPoints();
        CuiSurveyManager::setDefaultResourceForTool(m_surveyTool, m_resourceName);
        ClientCommandQueue::enqueueCommand(std::string("requestSurvey"), m_surveyTool, m_resourceName);
    }

    if (context == m_getCoreSampleButton)
    {
        if (m_resourceName.empty())
        {
            CuiMessageBox::createInfoBox(CuiStringIdsDialogs::survey_select_resource().localize(), nullptr, true);
            return;
        }
        CuiSurveyManager::setDefaultResourceForTool(m_surveyTool, m_resourceName);
        ClientCommandQueue::enqueueCommand(std::string("requestCoreSample"), m_surveyTool, m_resourceName);
    }
}

void SwgCuiSurvey::OnGenericSelectionChanged(UIWidget *context)
{
    if (context != m_resourceTree)
        return;
    ResourceTreeFace *const tree = treeFace();
    if (!tree)
        return;

    const int row = tree->getLastSelectedRow();
    if (row == -1)
        return;
    const UIDataSourceContainer *const node = tree->getDataSourceContainerAtRow(row);
    if (!node)
        return;

    const Unicode::String name = UIUnicode::narrowToWide(node->GetName());
    CuiSurveyManager::setDefaultResourceForTool(m_surveyTool, name);
    m_resourceName = name;

    const NetworkId resource = ResourceTypeManager::findTypeByName(name);
    std::string parentClass;
    ResourceTypeManager::findTypeParent(resource, parentClass);
    if (parentClass.empty())
    {
        ResourceViewer::setObject(m_viewer, nullptr);
        return;
    }

    Object *const object = static_cast<Object *>(ResourceIconManager::getObjectForClass(parentClass));
    ResourceViewer::setObject(m_viewer, object);
    ResourceViewer::setViewDirty(m_viewer, true);
    ResourceViewer::Face *const iconViewer = ResourceViewer::face(m_viewer);
    if (iconViewer)
        iconViewer->setCameraForceTarget(true);
    ResourceViewer::recomputeZoom(m_viewer);
    if (iconViewer)
        iconViewer->setCameraForceTarget(false);
    ResourceViewer::setViewDirty(m_viewer, true);
}

void SwgCuiSurvey::setResourceData(const ResourceListForSurveyMessage &message)
{
    m_resources.clear();
    for (std::vector<UIWidget *>::iterator it = m_resourceIcons.begin(); it != m_resourceIcons.end(); ++it)
    {
        if (*it)
            (*it)->Detach(nullptr);
    }
    m_resourceIcons.clear();
    m_resourceTreeMapping.clear();

    m_resourceType->SetText(UIUnicode::narrowToWide(message.getType()));

    ResourceTreeFace *const tree = treeFace();
    UIDataSourceContainer *const dsc = tree ? tree->getDataSourceContainer() : nullptr;      // tree + 0x120
    if (dsc)
    {
        dsc->Attach(nullptr);                                                         // vtable +0x10
        tree->setDataSourceContainer(nullptr, true);
        dsc->Clear();                                                                 // vtable +0x74
    }

    const std::vector<NetResourceListDataItem> &resources = message.getData();
    m_surveyTool = NetworkId(static_cast<NetworkId::NetworkIdType>(message.getSurveyToolId()));
    CuiSurveyManager::setCurrentTool(m_surveyTool);
    m_resourceName = CuiSurveyManager::getDefaultResourceForTool(m_surveyTool);

    UIDataSourceContainer *lastResource = nullptr;
    for (std::vector<NetResourceListDataItem>::const_iterator it = resources.begin(); it != resources.end(); ++it)
    {
        const NetworkId id(static_cast<NetworkId::NetworkIdType>(it->resourceId));
        const Unicode::String resourceName = UIUnicode::narrowToWide(it->resourceName);
        ResourceTypeManager::setTypeInfo(id, resourceName, it->parentClassName);
        m_resources.push_back(id);

        // the names from the resource up to (not including) the root class "resource"
        std::vector<Unicode::String> parents;
        parents.push_back(resourceName);
        for (ResourceClassObject *classObject = ResourceTypeManager::findTypeParent(id); classObject; classObject = classObject->getParent())
        {
            if (classObject->getResourceClassName() == "resource")
                break;
            parents.push_back(UIUnicode::narrowToWide(classObject->getFriendlyName()));      // narrowToWide of the std::string at +0x14
        }

        UIDataSourceContainer *currentParent = dsc;
        while (!parents.empty())
        {
            const Unicode::String current = parents.back();
            parents.pop_back();

            const std::map<Unicode::String, UIDataSourceContainer *>::const_iterator found = m_resourceTreeMapping.find(current);
            if (found != m_resourceTreeMapping.end())
            {
                currentParent = found->second;
                continue;
            }

            UIDataSourceContainer *const node = new UIDataSourceContainer;
            if (currentParent)
                currentParent->AddChild(node);                                        // vtable +0x40
            node->SetName(UIUnicode::wideToNarrow(current));
            node->SetProperty(propText(), current);                                   // vtable +0x2c
            node->SetProperty(propSelectable(), UIUnicode::narrowToWide("true"));
            node->SetProperty(propColorIndex(), UIUnicode::narrowToWide("1"));
            if (currentParent)
            {
                currentParent->SetProperty(propSelectable(), UIUnicode::narrowToWide("false"));
                currentParent->SetProperty(propColorIndex(), UIUnicode::narrowToWide("2"));
            }
            m_resourceTreeMapping[current] = node;
            if (current == m_resourceName)
                lastResource = node;
            currentParent = node;
        }
    }

    if (!tree)
        return;
    tree->setDataSourceContainer(dsc, true);
    if (dsc)
        dsc->Detach(nullptr);                                                         // vtable +0x14
    tree->setAllRowsExpanded(true);
    tree->removeRowSelection(tree->getLastSelectedRow());
    OnGenericSelectionChanged(m_resourceTree);                                        // vtable +0x6c

    if (lastResource)
    {
        int row = 0;
        if (tree->findDataNodeByDataSource(*lastResource, row))
        {
            tree->selectRow(row);
            tree->scrollToRow(row);
        }
    }
}

void SwgCuiSurvey::setSurveyData(const SurveyMessage &message)
{
    clearPoints();
    const std::vector<NetSurveyDataItem> &data = message.getData();
    if (data.empty())
    {
        // the original reads the first element of the empty vector here (a null pointer); the "nothing found" message is what a survey without a single point deserves
        CuiSystemMessageManager::sendFakeSystemMessage(CuiStringIdsDialogs::survey_nothingfound().localize(), false);
        return;
    }

    const int baseRange = getRange(data);
    {
        const X87::Rounder r;
        m_range = static_cast<int>(r(static_cast<double>(baseRange) * static_cast<double>(c_mapBuffer)));      // fild / fmul 1.333333f / __ftol
    }
    m_surveyLoc = getDataCenterPoint(data);
    const std::pair<float, float> efficiency = getDataEfficiencyRange(data);
    m_minEfficiency = efficiency.first;
    m_maxEfficiency = efficiency.second;

    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%dm", baseRange);
    m_rangeText->SetText(UIUnicode::narrowToWide(buffer));

    bool foundSomePoint = false;
    for (std::vector<NetSurveyDataItem>::const_iterator it = data.begin(); it != data.end(); ++it)
    {
        if (c_thresholdMin < it->efficiency)
        {
            addSurveyIcon(*it, it->efficiency);
            foundSomePoint = true;
        }
    }
    if (!foundSomePoint)
        CuiSystemMessageManager::sendFakeSystemMessage(CuiStringIdsDialogs::survey_nothingfound().localize(), false);

    m_hasSurvey = true;
    m_mapDirty = true;
}

int SwgCuiSurvey::getRange(const std::vector<NetSurveyDataItem> &data)
{
    if (data.empty())
        return 0;
    float minX = data.front().x;
    float maxX = data.front().x;
    float minZ = data.front().z;
    float maxZ = data.front().z;
    for (std::vector<NetSurveyDataItem>::const_iterator it = data.begin(); it != data.end(); ++it)
    {
        if (it->x < minX)
            minX = it->x;
        if (maxX < it->x)
            maxX = it->x;
        if (it->z < minZ)
            minZ = it->z;
        if (maxZ < it->z)
            maxZ = it->z;
    }
    const X87::Rounder r;
    const int xRange = static_cast<int>(r(static_cast<double>(maxX) - static_cast<double>(minX)));       // fsub / __ftol
    const int zRange = static_cast<int>(r(static_cast<double>(maxZ) - static_cast<double>(minZ)));
    return xRange > zRange ? xRange : zRange;
}

Vector SwgCuiSurvey::getDataCenterPoint(const std::vector<NetSurveyDataItem> &data)
{
    const X87::Rounder r;
    double sumX = 0.0;
    double sumZ = 0.0;
    double count = 0.0;
    for (std::vector<NetSurveyDataItem>::const_iterator it = data.begin(); it != data.end(); ++it)
    {
        sumX = r(sumX + static_cast<double>(it->x));
        sumZ = r(sumZ + static_cast<double>(it->z));
        count = r(count + 1.0);
    }
    const double inverse = r(1.0 / count);                                            // fdivr 1.0
    return Vector(static_cast<float>(r(inverse * sumX)), 0.0f, static_cast<float>(r(inverse * sumZ)));
}

std::pair<float, float> SwgCuiSurvey::getDataEfficiencyRange(const std::vector<NetSurveyDataItem> &data)
{
    if (data.empty())
        return std::make_pair(0.0f, 0.0f);
    float minEfficiency = data.front().efficiency;
    float maxEfficiency = data.front().efficiency;
    for (std::vector<NetSurveyDataItem>::const_iterator it = data.begin(); it != data.end(); ++it)
    {
        if (it->efficiency < minEfficiency)
            minEfficiency = it->efficiency;
        if (maxEfficiency < it->efficiency)
            maxEfficiency = it->efficiency;
    }
    return std::make_pair(minEfficiency, maxEfficiency);
}

UIPoint SwgCuiSurvey::convertMapSpacePointToUIPoint(const Vector &worldLoc) const
{
    return mapSpaceToUI(m_range, m_surveyLoc, m_mapWidth, m_mapHeight, worldLoc);
}

UIPoint SwgCuiSurvey::mapSpaceToUI(int range_, const Vector &surveyLoc, int mapWidth, int mapHeight, const Vector &worldLoc)
{
    const X87::Rounder r;
    const double range = static_cast<double>(range_);
    const double half = r(0.5 * range);
    const double upperLeftX = r(static_cast<double>(surveyLoc.x) - half);             // fsub st(1)
    const double upperLeftZ = r(half + static_cast<double>(surveyLoc.z));             // fadd [surveyLoc.z]
    const double yProportion = -r(r(static_cast<double>(worldLoc.z) - upperLeftZ) / range);       // fsub / fdiv / fchs
    const double xProportion = r(r(static_cast<double>(worldLoc.x) - upperLeftX) / range);
    const int y = static_cast<int>(r(yProportion * static_cast<double>(mapHeight)));              // fimul / __ftol
    const int x = static_cast<int>(r(xProportion * static_cast<double>(mapWidth)));
    return UIPoint(x, y);
}

Vector SwgCuiSurvey::convertUIPointToMapSpace(const UIPoint &uiLoc) const
{
    return uiToMapSpace(m_range, m_surveyLoc, m_mapWidth, m_mapHeight, uiLoc);
}

Vector SwgCuiSurvey::uiToMapSpace(int range_, const Vector &surveyLoc, int mapWidth, int mapHeight, const UIPoint &uiLoc)
{
    const X87::Rounder r;
    const double range = static_cast<double>(range_);
    const double half = r(0.5 * range);
    const float upperLeftX = static_cast<float>(r(static_cast<double>(surveyLoc.x) - half));      // fstp dword [ebp-8]
    const double upperLeftZ = r(half + static_cast<double>(surveyLoc.z));
    const double yMapSpace = r(upperLeftZ - r(r(static_cast<double>(uiLoc.y) / static_cast<double>(mapHeight)) * range));      // fild / fidiv / fmul / fsubp
    const double xMapSpace = r(r(r(static_cast<double>(uiLoc.x) / static_cast<double>(mapWidth)) * range) + static_cast<double>(upperLeftX));
    return Vector(static_cast<float>(xMapSpace), 0.0f, static_cast<float>(yMapSpace));
}

void SwgCuiSurvey::addSurveyIcon(const NetSurveyDataItem &item, float efficiency)
{
    UIPage *const icon = static_cast<UIPage *>(m_sampleIcon->DuplicateObject());      // vtable +0x6c
    icon->SetVisible(true);                                                           // vtable +0xb4

    const UIPoint point = convertMapSpacePointToUIPoint(Vector(item.x, item.y, item.z));
    const int size = icon->GetSize().x;

    UIText *const text = dynamic_cast<UIText *>(icon->GetChild("text"));              // vtable +0x4c + dynamic_cast
    const X87::Rounder r;
    int percent = static_cast<int>(std::floor(r(static_cast<double>(efficiency) * 100.0)));       // fmul 100.0, floor, __ftol
    if (percent > 100)
        percent = 100;
    if (percent < 0)
        percent = 0;
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%d", percent);
    std::string label(buffer);
    label += "%";
    if (text)
        text->SetText(UIUnicode::narrowToWide(label));

    const int half = size / 2;                                                        // cdq / sub / sar
    icon->SetLocation(UIPoint(point.x - half, point.y - half), false);

    const float rangeValue = static_cast<float>(r(r(static_cast<double>(efficiency) - static_cast<double>(m_minEfficiency)) / r(static_cast<double>(m_maxEfficiency) - static_cast<double>(m_minEfficiency))));
    if (text)
        text->SetTextColor(CraftWidgets::lerpColor(UIColor::cyan, UIColor::red, rangeValue));

    m_mapBack->AddChild(icon);                                                        // vtable +0x40
    icon->Link();                                                                     // vtable +0x68
    m_icons.push_back(icon);
}

void SwgCuiSurvey::clearPoints()
{
    for (std::vector<UIPage *>::iterator it = m_icons.begin(); it != m_icons.end(); ++it)
        (*it)->SetVisible(false);                                                     // vtable +0xb4
    m_icons.clear();
}

void SwgCuiSurvey::updateMap(ClientProceduralTerrainAppearance *terrain)
{
    if (!m_mapDirty)
        return;

    const float range = static_cast<float>(m_range);
    if (m_groundMap->updateRadarShader(m_surveyLoc, range, terrain, true))
        m_lastMapUpdate = Graphics::getFrameNumber();

    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%1.0f m", static_cast<double>(range));     // the text is never used
    m_mapDirty = false;
}

NetworkId SwgCuiSurvey::getResourceAtPosition(int index) const
{
    return m_resources[static_cast<size_t>(index)];
}

UIWidget *SwgCuiSurvey::getResourceIconAtPosition(int index) const
{
    return m_resourceIcons[static_cast<size_t>(index)];
}

void SwgCuiSurvey::setHere()
{
    Object *const player = Game::getPlayer();
    const Transform &transform = player->getTransform_o2w();
    const UIPoint point = convertMapSpacePointToUIPoint(transform.getPosition_p());

    int x = point.x - m_hereIcon->GetSize().x;
    int y = point.y - m_hereIcon->GetSize().y;

    const UIPoint &mapLocation = m_groundMap->GetLocation();
    const UISize &mapSize = m_groundMap->GetSize();
    const UISize &iconSize = m_hereIcon->GetSize();
    if (x < mapLocation.x)
        x = mapLocation.x;
    else if (x > mapLocation.x - iconSize.x + mapSize.x)
        x = mapLocation.x - iconSize.x + mapSize.x;
    if (y < mapLocation.y)
        y = mapLocation.y;
    else if (y > mapLocation.y + (mapSize.y - iconSize.y))
        y = mapLocation.y + (mapSize.y - iconSize.y);
    m_hereIcon->SetLocation(UIPoint(x, y), false);

    const Vector frameK = transform.getLocalFrameK_p();
    const X87::Rounder r;
    const double theta = r(std::atan2(static_cast<double>(frameK.x), static_cast<double>(frameK.z)));   // fpatan (its result is rounded to the precision control)
    const double twoPi = static_cast<double>(c_pi) + static_cast<double>(c_pi);
    double rotation;
    if (!(theta < 0.0))
        rotation = r(theta / twoPi);
    else
        rotation = r(1.0 - (-r(theta / twoPi)));                                      // fdivp / fchs / fsubr 1.0
    char buffer[64];
    _gcvt(rotation, 3, buffer);
    m_hereIcon->SetProperty(UIWidget::PropertyName::Rotation, UIUnicode::narrowToWide(buffer));       // vtable +0x2c
    m_hereIcon->SetVisible(true);                                                     // vtable +0xb4
}
