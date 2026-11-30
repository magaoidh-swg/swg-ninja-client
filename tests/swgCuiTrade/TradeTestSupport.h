// TradeTestSupport.h -- TEST-ONLY helpers shared by the trade tests: a page loader that knows the widgets the trade and splitter pages use (including a stand-in for the
// 3D viewer widget), the recording hosts (SwgCuiTradeHost, ClientSecureTradeManager::Host, CuiManagersHost) and the fake inventory views of the trade panel.
#ifndef SWG_TESTS_SWGCUITRADE_SUPPORT_H
#define SWG_TESTS_SWGCUITRADE_SUPPORT_H

#include "AbstractFile.h"
#include "ClientSecureTradeManager.h"
#include "CuiIconViewer.h"
#include "CuiMediator.h"
#include "GameNetworkMessage.h"
#include "LocalizationManager.h"
#include "SwgCuiContainerProvider.h"
#include "SwgCuiTradeHost.h"
#include "UIBaseObject.h"
#include "CuiDragInfo.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIFontCharacter.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITextStyle.h"
#include "UITextboxStyle.h"
#include "UITextbox.h"
#include "UIUnknown.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace TradeTest
{
    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }
    inline Unicode::String U(const std::string &s) { return Unicode::narrowToWide(s); }

    // the localization manager every test installs: every table is missing, so StringId::localize gives "[table]:text"
    struct NullFileFactory : AbstractFileFactory
    {
        AbstractFile *createFile(const char *, const char *) override { return 0; }
    };
    inline void installLocalization()
    {
        if (!LocalizationManager::isInstalled())
        {
            Unicode::UnicodeNarrowStringVector locales;
            locales.push_back("en");
            LocalizationManager::install(new NullFileFactory, locales, false);
        }
    }

    // the 3D object viewer of the splitter page: records every call the splitter makes (CuiWidget3dObjectListViewer is the widget)
    class FakeViewer : public UIPage, public CuiIconViewer, public SwgCuiSplitterViewer
    {
    public:
        FakeViewer() : object(nullptr) {}
        virtual const char *GetTypeName() const { return "Viewer"; }
        virtual UIBaseObject *Clone() const { return new FakeViewer; }

        virtual UIWidget &widget() { return *this; }
        virtual Object *getLastObject() const { return object; }
        virtual void addObject(Object &) {}
        virtual void setText(TextOrigin, const Unicode::String &, const UIColor &) {}
        virtual void setOverlay(UIRectangleStyle *) {}
        virtual void setMouseCursor(UICursor *) {}
        virtual void setCustomDragWidget(CuiIconViewer *) {}
        virtual void setAlterObjects(bool b) { log.push_back(std::string("alterObjects:") + (b ? "1" : "0")); }
        virtual void setCameraPitch(float) {}
        virtual void setCameraLookAtCenter(bool b) { log.push_back(std::string("lookAtCenter:") + (b ? "1" : "0")); }
        virtual void setDragYawOk(bool b) { log.push_back(std::string("dragYawOk:") + (b ? "1" : "0")); }
        virtual void setPaused(bool b) { log.push_back(std::string("paused:") + (b ? "1" : "0")); }
        virtual void setRotateSpeed(float f) { log.push_back("rotateSpeed:" + std::to_string(static_cast<int>(f * 100))); }
        virtual void setCameraLodBias(float f) { log.push_back("lodBias:" + std::to_string(static_cast<int>(f * 100))); }
        virtual void setCameraForceTarget(bool b) { log.push_back(std::string("forceTarget:") + (b ? "1" : "0")); }
        virtual void setAutoZoomOutOnly(bool b) { log.push_back(std::string("autoZoomOutOnly:") + (b ? "1" : "0")); }
        virtual void setCameraTransformToObj(bool b) { log.push_back(std::string("transformToObj:") + (b ? "1" : "0")); }
        virtual void setCameraLodBiasOverride(bool b) { log.push_back(std::string("lodBiasOverride:") + (b ? "1" : "0")); }
        virtual void setDrawName(bool) {}
        virtual void setFitDistanceFactor(float) {}
        virtual void setObject(Object *o) { object = o; log.push_back("setObject"); }
        virtual void setCameraZoomInWhileTurn(bool b) { log.push_back(std::string("zoomInWhileTurn:") + (b ? "1" : "0")); }
        Object *object;
        std::vector<std::string> log;
        virtual ~FakeViewer() {}
    };

    // a text box with a style (the real pages give theirs a style; the caret code of UITextbox needs one): a synthetic 12 pixel font like the one of tests/ui
    inline UITextboxStyle *sharedTextboxStyle()
    {
        static UITextboxStyle *style = nullptr;
        if (!style)
        {
            UITextStyle *font = new UITextStyle;
            font->SetName("fnt");
            font->SetProperty(UILowerString("Leading"), W("12"));
            for (int c = 32; c < 127; ++c)
            {
                UIFontCharacter *g = new UIFontCharacter;
                g->SetName("g" + std::to_string(c));
                g->SetProperty(UILowerString("Code"), W(std::to_string(c).c_str()));
                g->SetProperty(UILowerString("Advance"), W(std::to_string(5 + (c * 7) % 6).c_str()));
                g->SetProperty(UILowerString("SourceRect"), W("0,0,5,12"));
                g->Attach(nullptr);
                font->AddChild(g);
            }
            font->Attach(nullptr);
            style = new UITextboxStyle;
            style->SetName("tbs");
            style->SetTextStyle(0, font);
        }
        return style;
    }

    class StyledTextbox : public UITextbox
    {
    public:
        StyledTextbox() { SetStyle(sharedTextboxStyle()); SetSize(UISize(200, 20)); }
        virtual UIBaseObject *Clone() const { return new StyledTextbox; }
        virtual ~StyledTextbox() {}
    };

    // a widget that shows a game object (the 3D object widgets): the source of an object drag
    class FakeIcon : public UIPage, public CuiDragObjectSource
    {
    public:
        FakeIcon() : object(nullptr) {}
        virtual const char *GetTypeName() const { return "Icon"; }
        virtual UIBaseObject *Clone() const { return new FakeIcon; }
        virtual Object *getDragSourceObject() const { return object; }
        Object *object;
        virtual ~FakeIcon() {}
    };

    class TestLoader : public UILoader
    {
    public:
        explicit TestLoader(bool styledTextbox = true)
        {
            if (styledTextbox)
                AddToken("Textbox", &m_styledTextbox);
            else
                AddToken("Textbox", &m_textbox);
            AddToken("Icon", &m_icon);
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Checkbox", &m_checkbox);
            AddToken("Text", &m_text);
            AddToken("Sliderbar", &m_slider);
            AddToken("Image", &m_image);
            AddToken("Composite", &m_composite);
            AddToken("Viewer", &m_viewer);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UICheckbox> m_checkbox;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<StyledTextbox> m_styledTextbox;
        UIStandardLoader<FakeIcon> m_icon;
        UIStandardLoader<UISliderbar> m_slider;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<FakeViewer> m_viewer;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        TestLoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // ---- the fake inventory views of the trade panel -------------------------------------------------------------------------------------------------
    struct FakeContainerView : public SwgCuiTradeContainerView
    {
        FakeContainerView() : volumePage(nullptr), provider(nullptr), activated(0), deactivated(0) {}
        virtual void activate() { ++activated; }
        virtual void deactivate() { ++deactivated; }
        virtual void setContainerProvider(SwgCuiContainerProvider *p) { provider = p; }
        virtual UIWidget *getVolumePage() { return volumePage; }
        UIWidget *volumePage;
        SwgCuiContainerProvider *provider;
        int activated, deactivated;
    };

    struct FakeInfoView : public SwgCuiTradeInfoView
    {
        FakeInfoView() : activated(0), deactivated(0), connected(0), disconnected(0) {}
        virtual void activate() { ++activated; }
        virtual void deactivate() { ++deactivated; }
        virtual void connectToSelection(SwgCuiTradeContainerView &) { ++connected; }
        virtual void disconnectFromSelection(SwgCuiTradeContainerView &) { ++disconnected; }
        int activated, deactivated, connected, disconnected;
    };

    // ---- the recording SwgCuiTradeHost ----------------------------------------------------------------------------------------------------------------
    struct TradeHost : public SwgCuiTradeHost
    {
        TradeHost() : cash(0), bank(0), hasPlayer(true), playerName(U("Player")), range(0.0f), hasRange(false), rangeCalls(0), splitCommandHash(0) {}

        int cash, bank;
        bool hasPlayer;
        Unicode::String playerName;
        OtherFacts other;
        float range;
        bool hasRange;
        int rangeCalls;
        std::vector<Unicode::String> infoBoxes;
        std::vector<Unicode::String> systemMessages;
        std::vector<std::pair<std::string, Unicode::String> > actions;
        std::vector<FakeContainerView *> containers;   // owned by the panels (deleted with them), kept for inspection while alive
        std::vector<FakeInfoView *> infos;
        std::map<int64_t, SplitSource> splitSources;
        std::map<int64_t, Unicode::String> resourceLabels;
        unsigned int splitCommandHash;
        NetworkId splitTarget;
        Unicode::String splitParams;
        int splitCommands = 0;

        virtual bool getPlayerMoney(int &c, int &b)
        {
            c = hasPlayer ? cash : 0;
            b = hasPlayer ? bank : 0;
            return hasPlayer;
        }
        virtual bool getPlayerName(Unicode::String &name)
        {
            if (!hasPlayer)
                return false;
            name = playerName;
            return true;
        }
        virtual OtherFacts getOtherFacts() { return other; }
        virtual bool getRangeForMenuType(int menuType, float &r)
        {
            ++rangeCalls;
            lastMenuType = menuType;
            if (!hasRange)
                return false;
            r = range;
            return true;
        }
        virtual void showInfoBox(const Unicode::String &t) { infoBoxes.push_back(t); }
        virtual void sendSystemMessage(const Unicode::String &t) { systemMessages.push_back(t); }
        virtual void performAction(const std::string &a, const Unicode::String &p) { actions.push_back(std::make_pair(a, p)); }
        virtual SwgCuiTradeContainerView *createContainerView(UIPage &page)
        {
            FakeContainerView *v = new FakeContainerView;
            v->volumePage = dynamic_cast<UIWidget *>(page.GetObjectFromPath("VolumePage"));
            containers.push_back(v);
            return v;
        }
        virtual SwgCuiTradeInfoView *createInfoView(UIPage &)
        {
            FakeInfoView *v = new FakeInfoView;
            infos.push_back(v);
            return v;
        }
        virtual SplitSource findSplitSource(const NetworkId &id)
        {
            std::map<int64_t, SplitSource>::const_iterator it = splitSources.find(id.getValue());
            return it == splitSources.end() ? SplitSource() : it->second;
        }
        virtual Unicode::String getResourceTypeLabel(const NetworkId &id)
        {
            std::map<int64_t, Unicode::String>::const_iterator it = resourceLabels.find(id.getValue());
            return it == resourceLabels.end() ? Unicode::String() : it->second;
        }
        virtual void enqueueSplitCommand(unsigned int hash, const NetworkId &target, const Unicode::String &params)
        {
            ++splitCommands;
            splitCommandHash = hash;
            splitTarget = target;
            splitParams = params;
        }
        int lastMenuType = -1;
    };

    // ---- the ClientSecureTradeManager host --------------------------------------------------------------------------------------------------------------
    struct ManagerHost : public ClientSecureTradeManager::Host
    {
        ManagerHost() : sent(0) {}
        std::set<int64_t> known;
        int sent;
        virtual ClientSecureTradeManager::ObjectInfo getObjectInfo(const NetworkId &id)
        {
            ClientSecureTradeManager::ObjectInfo info;
            info.exists = known.count(id.getValue()) != 0;
            info.isCreature = info.exists;
            return info;
        }
        virtual void appendSecureTradeMessage(ClientSecureTradeManager::TradeMessageId, const NetworkId &, const NetworkId &) {}
        virtual void sendNetworkMessage(const GameNetworkMessage &, bool) { ++sent; }
        virtual Unicode::String process(const StringId &, const Unicode::String &, const Unicode::String &, const Unicode::String &) { return Unicode::String(); }
        virtual void sendSystemMessage(const Unicode::String &) {}
    };
}

#endif
