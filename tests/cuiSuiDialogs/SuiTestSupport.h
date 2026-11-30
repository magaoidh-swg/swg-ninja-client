// SuiTestSupport.h -- TEST-ONLY helpers of the SUI and dialog tests: the loader tags of the widgets the SUI pages and the dialogs create, a volume page stand-in (the UI library
// has no UIVolumePage class), page loading from text and a recording CuiDialogsHost.
#ifndef SWG_TESTS_CUISUIDIALOGS_SUPPORT_H
#define SWG_TESTS_CUISUIDIALOGS_SUPPORT_H

#include "CuiDialogsHost.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIData.h"
#include "UIDataLoaders.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UILoaderSetup.h"
#include "UIMenuSetup.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIWidget.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace SuiTest
{
    // UIVolumePage stand-in: a page that answers the volume page type id; the swatches are its children
    class TestVolumePage : public UIPage
    {
    public:
        static const char *const TypeName;
        TestVolumePage() {}
        virtual bool IsA(const UITypeID type) const { return type == TUIVolumePage || UIPage::IsA(type); }
        virtual const char *GetTypeName() const { return TypeName; }
        virtual UIBaseObject *Clone() const { return new TestVolumePage; }
    protected:
        virtual ~TestVolumePage() {}
    };

    inline const char *const TestVolumePage::TypeName = "VolumePage";

    inline UIString W(const std::string &s) { return UIString(s.begin(), s.end()); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }

    // registers the loader tags once (the UILoader constructor takes the registered extensions)
    inline void registerTags()
    {
        static bool done = false;
        if (done)
            return;
        done = true;
        static const UIStandardLoader<UIText> text;
        static const UIStandardLoader<UITextbox> textbox;
        static const UIStandardLoader<UIButton> button;
        static const UIStandardLoader<UICheckbox> checkbox;
        static const UIStandardLoader<UIImage> image;
        static const UIStandardLoader<TestVolumePage> volume;
        UIDataLoaders::registerAll();
        UIMenuSetup::install();
        UILoaderSetup::registerExtension("Text", &text);
        UILoaderSetup::registerExtension("Textbox", &textbox);
        UILoaderSetup::registerExtension("Button", &button);
        UILoaderSetup::registerExtension("Checkbox", &checkbox);
        UILoaderSetup::registerExtension("Image", &image);
        UILoaderSetup::registerExtension("VolumePage", &volume);
    }

    // loads the document; returns the page called `pageName` below the document root (or the root)
    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        registerTags();
        UILoader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *root = tops.front();
        root->Attach(nullptr);
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    // the host the dialogs run against: palette variables by (object, name), the volume page, sounds, the profile directory, the conversation anchor
    struct FakeVariable : CuiPaletteVariable
    {
        FakeVariable(int *valueRef, int minimum, int maximum, int count) : value(valueRef), rangeMin(minimum), rangeMax(maximum), entries(count) {}
        int *value;
        int rangeMin, rangeMax, entries;
        virtual int getValue() const { return *value; }
        virtual void setValue(int v) { *value = v; }
        virtual void getRange(int &minimum, int &maximum) const { minimum = rangeMin; maximum = rangeMax; }
        virtual int getPaletteEntryCount() const { return entries; }
        virtual UIColor getPaletteEntry(int index) const { return UIColor(static_cast<unsigned char>(index), static_cast<unsigned char>(index * 2), static_cast<unsigned char>(index * 3), 255); }
    };

    struct TestDialogsHost : CuiDialogsHost
    {
        std::map<std::pair<int64_t, std::string>, int *> variables;      // (object, full name) -> the value
        std::map<std::pair<const Object *, std::string>, int *> objectVariables;
        std::map<std::pair<int64_t, std::string>, std::pair<int, int> > ranges;
        int paletteEntries = 8;
        std::vector<std::string> lookups;
        int selected = 0;
        std::vector<UIWidget *> items;
        UISize cellSize, padding;
        int cellSizeCalls = 0;
        int selectedSets = 0;
        int updateLayouts = 0;
        std::vector<std::string> sounds;
        std::vector<std::string> notes;
        std::string profile;
        bool hasProfile = true;
        int frame = 0;
        float frameTime = 0.016f;
        ConversationAnchorStatus anchorStatus = CAS_onScreen;
        float ax1 = 100, ay1 = 50, ax2 = 100, ay2 = 110;
        bool canSee = true;
        NetworkId lastAnchorTarget;

        CuiPaletteVariable *findPaletteVariable(const NetworkId &object, const std::string &fullName) override
        {
            lookups.push_back(fullName);
            const std::map<std::pair<int64_t, std::string>, int *>::const_iterator f = variables.find(std::make_pair(object.getValue(), fullName));
            if (f == variables.end())
                return nullptr;
            std::pair<int, int> r(0, 10);
            const std::map<std::pair<int64_t, std::string>, std::pair<int, int> >::const_iterator rr = ranges.find(f->first);
            if (rr != ranges.end())
                r = rr->second;
            return new FakeVariable(f->second, r.first, r.second, paletteEntries);
        }
        CuiPaletteVariable *findPaletteVariable(const Object &object, const std::string &fullName) override
        {
            lookups.push_back(fullName);
            const auto f = objectVariables.find(std::make_pair(&object, fullName));
            return f == objectVariables.end() ? nullptr : new FakeVariable(f->second, 0, 8, paletteEntries);
        }
        int volumePageGetSelectedIndex(UIWidget &) override { return selected; }
        void volumePageSetSelectedIndex(UIWidget &, int index) override { selected = index; ++selectedSets; }
        void volumePageSetCellSize(UIWidget &, const UISize &size) override { cellSize = size; ++cellSizeCalls; }
        void volumePageSetCellPadding(UIWidget &, const UISize &size) override { padding = size; }
        void volumePageGetItems(UIWidget &volume, std::vector<UIWidget *> &out) override
        {
            out.clear();
            UIBaseObject::UIObjectList children;
            volume.GetChildren(children);
            for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
                if ((*it)->IsA(TUIWidget))
                    out.push_back(static_cast<UIWidget *>(*it));
        }
        void volumePageUpdateLayout(UIWidget &) override { ++updateLayouts; }
        bool getProfileDirectoryName(std::string &out) override { out = profile; return hasProfile; }
        void playSound(const std::string &name) override { sounds.push_back(name); }
        void transitionNotify(const char *what) override { notes.push_back(what); }
        int getFrameNumber() override { return frame; }
        float getFrameTime() override { return frameTime; }
        ConversationAnchorStatus getConversationAnchor(const NetworkId &target, const void *, float &x1, float &y1, float &x2, float &y2) override
        {
            lastAnchorTarget = target;
            x1 = ax1;
            y1 = ay1;
            x2 = ax2;
            y2 = ay2;
            return anchorStatus;
        }
        bool canSeeTarget(const NetworkId &) override { return canSee; }
    };
}

#endif
