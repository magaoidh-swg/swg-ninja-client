// SocialTestSupport.h -- TEST-ONLY helpers of the mail / group / lottery tests: a page loader that knows the real widgets the mail / group / lottery pages use (Page, Data, Text, Textbox,
// Button, Image, Composite, Table) plus a stand-in for the VolumePage widget (the code base has no UIVolumePage), the recording SocialHost, a table model
// builder and string helpers.
#ifndef SWG_TESTS_SOCIAL_SUPPORT_H
#define SWG_TESTS_SOCIAL_SUPPORT_H

#include "SocialHost.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIWidget.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <cstring>
#include <string>
#include <vector>

namespace SocialTest
{
    typedef Unicode::String UStr;
    inline UStr W(const std::string &s) { return Unicode::narrowToWide(s); }
    inline std::string N(const UStr &s) { return Unicode::wideToNarrow(s); }

    // UIVolumePage (TUIVolumePage): a page that answers IsA for its type id (the real one lays its children out as a grid; the mail / lottery pages only ask for the page)
    class TestVolumePage : public UIPage
    {
    public:
        virtual bool IsA(const UITypeID t) const { return t == TUIVolumePage || UIPage::IsA(t); }
        virtual const char *GetTypeName() const { return "VolumePage"; }
        virtual UIBaseObject *Clone() const { return new TestVolumePage; }
        virtual ~TestVolumePage() {}
    };

    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("Button", &m_button);
            AddToken("Text", &m_text);
            AddToken("Textbox", &m_textbox);
            AddToken("Image", &m_image);
            AddToken("Composite", &m_composite);
            AddToken("Table", &m_table);
            AddToken("VolumePage", &m_volumePage);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIComposite> m_composite;
        UIStandardLoader<UITable> m_table;
        UIStandardLoader<TestVolumePage> m_volumePage;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // a table model with `columns` empty column data sources, set on the table
    inline UITableModelDefault *attachModel(UITable &table, int columns)
    {
        UITableModelDefault *const model = new UITableModelDefault;
        UIDataSourceContainer *const container = new UIDataSourceContainer;
        for (int i = 0; i < columns; ++i)
        {
            UIDataSource *const column = new UIDataSource;
            column->SetProperty(UILowerString("Type"), UIString(u"text"));       // the column's cell type
            container->AddChild(column);
        }
        model->SetDataSourceContainer(container);
        table.SetTableModel(model);
        return model;
    }

    // one status bar page (the layout of the retail "SwgCuiMfdStatusBar" pages)
    inline std::string barXml(const char *name, const char *width = "200")
    {
        std::string s = "<Page Name='";
        s += name;
        s += "' Size='";
        s += width;
        s += ",20'><Data Name='CodeData' ValueText='ValueText' current='frame.current' currentMax='frame.currentMax' recentMax='frame.recentMax' "
             "recentCurrent='frame.recentCurrent' normalMax='frame.normalMax' currentTick='frame.currentTick'/><Text Name='ValueText' Size='50,20'/>"
             "<Page Name='frame' Size='";
        s += width;
        s += ",20'><Page Name='current' Size='0,20'/><Page Name='currentMax' Size='0,20'/><Page Name='recentMax' Size='0,20'/><Page Name='recentCurrent' Size='0,20'/>"
             "<Page Name='normalMax' Size='0,20'/><Page Name='currentTick' Size='4,20'/></Page></Page>";
        return s;
    }

    // the status panel page of a group member (the "sample" of the group window): the layout SwgCuiStatusGround binds to, plus an IconFocus image
    inline std::string statusPageXml(const char *name)
    {
        std::string s = "<Page Name='";
        s += name;
        s += "' Size='300,40'><Data Name='CodeData' pageH='bars.barH' pageM='bars.barM' pageA='bars.barA' textName='textName' iconPosture='iconPosture' "
             "iconDifficulty='iconDifficulty' volumeStates='states' sampleStateIcon='states.sampleStateIcon' directionArrow='arrow'/>"
             "<Text Name='textName' Size='100,20'/><Image Name='iconPosture' Size='16,16'/><Image Name='iconDifficulty' Size='16,16'/><Image Name='arrow' Size='16,16'/>"
             "<Image Name='IconFocus' Size='16,16'/><Page Name='states' Size='100,20'><Image Name='sampleStateIcon' Size='16,16'/></Page><Page Name='bars' Size='300,60'>";
        s += barXml("barH") + barXml("barM") + barXml("barA");
        s += "</Page></Page>";
        return s;
    }

    inline UIPage *child(UIPage &page, const char *path) { return dynamic_cast<UIPage *>(page.GetObjectFromPath(path)); }
    inline UIWidget *widget(UIPage &page, const char *path) { return dynamic_cast<UIWidget *>(page.GetObjectFromPath(path)); }

    // the recording host: everything the social windows reach outside the UI library
    struct RecordingHost : SocialHost
    {
        std::vector<std::string> log;
        GroupObject *group = nullptr;
        NetworkId playerId = NetworkId(7);
        bool playerCreature = true;
        bool space = false;
        NetworkId lookAt = NetworkId::cms_invalid;
        std::vector<NetworkId> inWorld;
        int attachmentWidgets = 0;
        std::vector<std::string> sentSelections;
        std::vector<SocialHost::LotteryViewer *> viewers;

        bool isSpaceInterface() override { return space; }
        GroupObject *getPlayerGroup() override { return group; }
        NetworkId getPlayerId() override { return playerId; }
        bool hasPlayerCreature() override { return playerCreature; }
        NetworkId getPlayerLookAtTarget() override { return lookAt; }
        void setPlayerLookAtTarget(const NetworkId &id) override
        {
            lookAt = id;
            log.push_back("lookAt:" + std::to_string(id.getValue()));
        }
        bool isObjectInWorld(const NetworkId &id) override
        {
            for (size_t i = 0; i < inWorld.size(); ++i)
                if (inWorld[i] == id)
                    return true;
            return false;
        }
        bool openObjectMenu(const NetworkId &id, const UIPoint &point, bool usePopup) override
        {
            log.push_back("objectMenu:" + std::to_string(id.getValue()) + "@" + std::to_string(point.x) + "," + std::to_string(point.y) + (usePopup ? ":popup" : ""));
            return true;
        }
        UIWidget *createAttachmentWidget(const AttachmentData &, bool draggable) override
        {
            ++attachmentWidgets;
            log.push_back(draggable ? "attachmentWidget:drag" : "attachmentWidget");
            return new UIPage;
        }
        void createWaypointInDatapad(const WaypointDataBase &) override { log.push_back("saveWaypoint"); }
        bool makeAttachmentFromObject(Object &, AttachmentData &) override
        {
            log.push_back("attachmentFromObject");
            return false;
        }
        void sendLotterySelection(const NetworkId &containerId, const std::vector<NetworkId> &ids) override
        {
            std::string s = std::to_string(containerId.getValue()) + ":";
            for (size_t i = 0; i < ids.size(); ++i)
                s += (i ? "," : "") + std::to_string(ids[i].getValue());
            sentSelections.push_back(s);
        }
    };
}

#endif
