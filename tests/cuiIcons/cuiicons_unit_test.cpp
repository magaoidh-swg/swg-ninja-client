// cuiicons_unit_test -- behaviour of CuiDragInfo, CuiIconManager (+ CuiIconManagerObjectProperties, CuiIconManagerCallback) with hand derived expectations.
#include "TestHarness.h"
#include "CuiIconsTestSupport.h"

#include "AttachmentData.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ObjectNotification.h"
#include "ClientResourceContainerObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "ContainedByProperty.h"
#include "Crc.h"
#include "PerThreadData.h"
#include "LocalMachineOptionManager.h"
#include "CuiDragInfo.h"
#include "CuiIconManager.h"
#include "CuiIconManagerObjectProperties.h"
#include "ObjectAttributeManager.h"
#include "ObjectExternals.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "ResourceContainerObject.h"
#include "TangibleObject.h"
#include "UIPalette.h"
#include "WaypointData.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace CuiIconsTest;

namespace
{
    // ---------------------------------------------------------------------------------------------------------------------------------- objects
    class CountingNotification : public ObjectNotification
    {
    public:
        CountingNotification() : added(0) {}
        virtual void addToWorld(Object &) const { ++added; }
        mutable int added;
    };

    void setupObjects()
    {
        ClientObjectExternals::resetHooks();
        ClientObjectExternals::hooks().getTangibleNotification = []() -> const ObjectNotification * { static CountingNotification n; return &n; };
    }

    ClientObject *makeClientObject(const char *templateName = "object/test/shared_unit.iff")
    {
        return new ClientObject(new ClientObjectTemplate(templateName));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- widgets
    UIPage *makeWidget(const char *name)
    {
        UIPage *page = new UIPage;
        page->SetName(name);
        page->Attach(nullptr);
        return page;
    }

    void setProp(UIPage &page, const char *name, const char *value) { page.SetProperty(UILowerString(name), UIUnicode::narrowToWide(value)); }

    // a drag widget that supplies a game object (what CuiWidget3dObjectViewer / ListViewer do)
    class ObjectWidget : public UIPage, public CuiDragObjectSource
    {
    public:
        ObjectWidget() : object(nullptr) {}
        virtual Object *getDragSourceObject() const { return object; }
        Object *object;
    };

    // ---------------------------------------------------------------------------------------------------------------------------------- drag types
    void testDragTypes()
    {
        std::printf("-- drag types\n");
        CHECK_STR(CuiDragInfo::getDragTypeString(CuiDragInfoTypes::CDIT_object), "GameObject");
        CHECK_STR(CuiDragInfo::getDragTypeString(CuiDragInfoTypes::CDIT_command), "Command");
        CHECK_STR(CuiDragInfo::getDragTypeString(CuiDragInfoTypes::CDIT_attachmentData), "AttachmentData");
        CHECK_STR(CuiDragInfo::getDragTypeString(CuiDragInfoTypes::CDIT_macro), "Macro");
        CHECK(CuiDragInfo::getDragTypeString(CuiDragInfoTypes::CDIT_none) == nullptr);
        CHECK(CuiDragInfo::getDragTypeString(5) == nullptr && CuiDragInfo::getDragTypeString(-1) == nullptr);

        CHECK_EQ(CuiDragInfo::getDragType("GameObject"), CuiDragInfoTypes::CDIT_object);
        CHECK_EQ(CuiDragInfo::getDragType("Command"), CuiDragInfoTypes::CDIT_command);
        CHECK_EQ(CuiDragInfo::getDragType("Macro"), CuiDragInfoTypes::CDIT_macro);
        CHECK_EQ(CuiDragInfo::getDragType("AttachmentData"), CuiDragInfoTypes::CDIT_attachmentData);
        CHECK_EQ(CuiDragInfo::getDragType("macro"), CuiDragInfoTypes::CDIT_none);        // exact comparison
        CHECK_EQ(CuiDragInfo::getDragType("Command "), CuiDragInfoTypes::CDIT_none);
        CHECK_EQ(CuiDragInfo::getDragType(""), CuiDragInfoTypes::CDIT_none);

        CHECK(CuiDragInfo::caseInsensitiveCompare(W("macro"), W("MACRO")));
        CHECK(!CuiDragInfo::caseInsensitiveCompare(W("macro"), W("macros")));
        CHECK(!CuiDragInfo::caseInsensitiveCompare(W(""), W("")));                        // false for two empty strings
        CHECK(!CuiDragInfo::caseInsensitiveCompare(W("a"), W("b")));
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- set(widget)
    void testSetFromWidget()
    {
        std::printf("-- CuiDragInfo::set(widget)\n");
        CuiDragInfo defaulted;
        CHECK(!defaulted.ok() && defaulted.type == CuiDragInfoTypes::CDIT_none && !defaulted.commandValueValid && defaulted.commandValue == 0.0f);
        CHECK(defaulted.objectId.getNetworkId() == NetworkId::cms_invalid && defaulted.getAttachmentData() == nullptr && defaulted.getClientObject() == nullptr);

        // no DragType: the name is read, nothing else
        UIPage *w = makeWidget("w");
        setProp(*w, "DragInfoName", "Fire");
        CuiDragInfo info(*w);
        CHECK(!info.ok());
        CHECK(info.name == W("Fire"));

        // Command, with and without the value
        setProp(*w, "DragType", "Command");
        setProp(*w, "CmdName", "attack");
        setProp(*w, "CmdStr", "/attack target");
        info.set(*w);
        CHECK_EQ(info.type, CuiDragInfoTypes::CDIT_command);
        CHECK(info.cmd == "attack" && info.str == "/attack target" && !info.commandValueValid);
        CHECK(info.name == W("Fire"));
        setProp(*w, "DragCommandValue", "2.5");
        info.set(*w);
        CHECK(info.commandValueValid && info.commandValue == 2.5f);

        // the drag type compares ignoring case and UICommand / SkillCommand are commands too
        setProp(*w, "DragType", "uicommand");
        info.set(*w);
        CHECK_EQ(info.type, CuiDragInfoTypes::CDIT_command);
        setProp(*w, "DragType", "SKILLCOMMAND");
        info.set(*w);
        CHECK_EQ(info.type, CuiDragInfoTypes::CDIT_command);

        // a command widget without the properties: both strings stay empty, the type is still command
        UIPage *bare = makeWidget("bare");
        setProp(*bare, "DragType", "Command");
        info.set(*bare);
        CHECK_EQ(info.type, CuiDragInfoTypes::CDIT_command);
        CHECK(info.cmd.empty() && info.str.empty() && info.name.empty() && !info.commandValueValid);

        // a second set starts from nothing
        info.set(*w);
        CHECK(!info.cmd.empty());
        info.set(*bare);
        CHECK(info.cmd.empty());

        // Macro: the value is never valid; the type comes from the exact spelling
        UIPage *m = makeWidget("m");
        setProp(*m, "DragType", "Macro");
        setProp(*m, "CmdName", "custom_macro_0001");
        setProp(*m, "DragCommandValue", "9");
        info.set(*m);
        CHECK_EQ(info.type, CuiDragInfoTypes::CDIT_macro);
        CHECK(info.cmd == "custom_macro_0001" && !info.commandValueValid && info.commandValue == 0.0f);
        setProp(*m, "DragType", "macro");
        info.set(*m);
        CHECK_EQ(info.type, CuiDragInfoTypes::CDIT_none);                                  // ci match, but getDragType is exact
        CHECK(info.cmd == "custom_macro_0001");

        // an unknown drag type
        setProp(*m, "DragType", "Banana");
        info.set(*m);
        CHECK(!info.ok());

        // GameObject needs a widget that supplies the object
        UIPage *plain = makeWidget("plain");
        setProp(*plain, "DragType", "GameObject");
        info.set(*plain);
        CHECK(!info.ok());
        ObjectWidget *ow = new ObjectWidget;
        ow->Attach(nullptr);
        ow->SetName("ow");
        setProp(*ow, "DragType", "gameobject");
        info.set(*ow);
        CHECK(!info.ok());                                                                  // the widget has no object
        ClientObject *object = makeClientObject();
        object->setNetworkId(NetworkId(4711));
        ow->object = object;
        info.set(*ow);
        CHECK_EQ(info.type, CuiDragInfoTypes::CDIT_object);
        CHECK(info.objectId.getNetworkId() == NetworkId(4711));
        CHECK(info.getClientObject() == nullptr);                                           // the object is not registered with a NetworkIdManager here
        info.clear();
        CHECK(!info.ok() && info.objectId.getNetworkId() == NetworkId::cms_invalid && info.name.empty());
        delete object;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- setWidget
    void testSetWidget()
    {
        std::printf("-- CuiDragInfo::setWidget\n");
        UIPage *w = makeWidget("target");
        UIString value;

        CuiDragInfo cmd;
        cmd.type = CuiDragInfoTypes::CDIT_command;
        cmd.name = W("Heal");
        cmd.str = "/heal";
        cmd.cmd = "";
        cmd.commandValue = 3.0f;
        cmd.commandValueValid = true;
        w->SetProperty(UILowerString("CmdName"), W("stale"));
        w->SetProperty(UILowerString("Tooltip"), W("tip"));
        cmd.setWidget(*w);
        CHECK(w->GetProperty(UILowerString("DragType"), value) && value == W("Command"));
        CHECK(w->GetProperty(UILowerString("CmdStr"), value) && value == W("/heal"));
        CHECK(!w->GetProperty(UILowerString("CmdName"), value));                           // an empty cmd removes the property
        CHECK(w->GetProperty(UILowerString("DragCommandValue"), value));
        CHECK(w->GetProperty(UILowerString("DragInfoName"), value) && value == W("Heal"));
        // setWidget calls RemoveProperty("Tooltip"); UIBaseObject::RemoveProperty only erases dynamic map entries, and Tooltip is a native UIWidget field, so nothing observable here
        bool dragable = false;
        CHECK(w->GetPropertyBoolean(UILowerString("Dragable"), dragable) && dragable);

        // the value only when valid
        cmd.commandValueValid = false;
        cmd.setWidget(*w);
        CHECK(!w->GetProperty(UILowerString("DragCommandValue"), value));

        // the widget reads back as the same info
        CuiDragInfo back(*w);
        CHECK_EQ(back.type, CuiDragInfoTypes::CDIT_command);
        CHECK(back.str == "/heal" && back.cmd.empty() && back.name == W("Heal"));
        CHECK(!(back < cmd) && !(cmd < back));

        // macro and object
        CuiDragInfo macro;
        macro.type = CuiDragInfoTypes::CDIT_macro;
        macro.cmd = "custom_macro_0002";
        macro.setWidget(*w);
        CHECK(w->GetProperty(UILowerString("DragType"), value) && value == W("Macro"));
        CHECK(w->GetProperty(UILowerString("CmdName"), value) && value == W("custom_macro_0002"));
        CHECK(!w->GetProperty(UILowerString("CmdStr"), value) && !w->GetProperty(UILowerString("DragInfoName"), value));

        CuiDragInfo object;
        object.type = CuiDragInfoTypes::CDIT_object;
        object.setWidget(*w);
        CHECK(w->GetProperty(UILowerString("DragType"), value) && value == W("GameObject"));
        CHECK(!w->GetProperty(UILowerString("CmdName"), value) && !w->GetProperty(UILowerString("CmdStr"), value));

        // nothing: no drag type is written, but the widget becomes dragable
        UIPage *w2 = makeWidget("target2");
        CuiDragInfo none;
        none.setWidget(*w2);
        CHECK(!w2->GetProperty(UILowerString("DragType"), value));
        CHECK(w2->GetPropertyBoolean(UILowerString("Dragable"), dragable) && dragable);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- ordering
    void testOrdering()
    {
        std::printf("-- CuiDragInfo ordering (std::map key)\n");
        CuiDragInfo a, b;
        CHECK(!(a < b) && !(b < a));
        a.type = CuiDragInfoTypes::CDIT_object;
        b.type = CuiDragInfoTypes::CDIT_command;
        CHECK(a < b && !(b < a));                                                          // type first
        b.type = a.type;
        a.objectId = CachedNetworkId(NetworkId(5));
        b.objectId = CachedNetworkId(NetworkId(9));
        CHECK(a < b && !(b < a));                                                          // then the object id
        b.objectId = a.objectId;
        a.cmd = "a";
        b.cmd = "b";
        CHECK(a < b && !(b < a));                                                          // then cmd
        b.cmd = a.cmd;
        a.str = "x";
        b.str = "y";
        CHECK(a < b && !(b < a));                                                          // then str
        b.str = a.str;
        a.name = W("n1");
        b.name = W("n2");
        CHECK(a < b && !(b < a));                                                          // then name
        b.name = a.name;
        a.commandValue = 1.0f;
        b.commandValue = 2.0f;
        CHECK(!(a < b) && !(b < a));                                                       // the values count only when the left side has one
        a.commandValueValid = true;
        CHECK(a < b && !(b < a));
        b.commandValueValid = true;
        CHECK(a < b && !(b < a));
        b.commandValue = 1.0f;
        CHECK(!(a < b) && !(b < a));

        // a copy compares equal and owns its attachment
        CuiDragInfo c(a);
        CHECK(!(a < c) && !(c < a));
        std::map<CuiDragInfo, int> m;
        m[a] = 1;
        m[b] = 2;
        CHECK_EQ(m.size(), static_cast<size_t>(1));
        CHECK_EQ(m[c], 2);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- attachment data
    void testAttachment()
    {
        std::printf("-- CuiDragInfo attachment data (packToOob)\n");
        WaypointDataBase *wp = new WaypointDataBase;
        wp->setName(W("Home"));
        wp->m_color = 3;
        wp->m_active = true;
        OutOfBand<WaypointDataBase> oob(static_cast<char>(OutOfBandPackager::OT_waypointData), 0, wp);
        AttachmentData ad;
        CHECK(ad.set(oob));
        CHECK(ad.isValid() && ad.getType() == AttachmentData::T_waypoint);

        CuiDragInfo info;
        info.name = W("old");
        info.cmd = "old";
        info.commandValueValid = true;
        info.set(ad);
        CHECK_EQ(info.type, CuiDragInfoTypes::CDIT_attachmentData);
        CHECK(info.getAttachmentData() && info.getAttachmentData() != &ad && info.getAttachmentData()->getType() == AttachmentData::T_waypoint);
        CHECK(info.cmd.empty() && !info.commandValueValid && info.commandValue == 0.0f);
        CHECK(info.name.empty());                                                          // set(ad) starts with clear()

        UIPage *w = makeWidget("attach");
        info.setWidget(*w);
        UIString value;
        CHECK(w->GetProperty(UILowerString("DragType"), value) && value == W("AttachmentData"));
        Unicode::String expected;
        OutOfBandPackager::pack(*wp, -3, expected);                                        // position -3 (0xfffffffd)
        CHECK(w->GetProperty(UILowerString("DragOob"), value) && value == expected);

        // and back: the drag info of that widget holds an equal waypoint
        CuiDragInfo back(*w);
        CHECK_EQ(back.type, CuiDragInfoTypes::CDIT_attachmentData);
        CHECK(back.getAttachmentData() && back.getAttachmentData()->getType() == AttachmentData::T_waypoint);
        const WaypointDataBase *got = back.getAttachmentData() ? back.getAttachmentData()->getWaypointData() : nullptr;
        CHECK(got && got->m_name == W("Home") && got->m_color == 3 && got->m_active);

        // an attachment drag info without attachment removes the property
        CuiDragInfo empty;
        empty.type = CuiDragInfoTypes::CDIT_attachmentData;
        empty.setWidget(*w);
        CHECK(!w->GetProperty(UILowerString("DragOob"), value));

        // an empty / garbage oob gives an invalid attachment
        UIPage *w2 = makeWidget("attach2");
        setProp(*w2, "DragType", "AttachmentData");
        CuiDragInfo none(*w2);
        CHECK_EQ(none.type, CuiDragInfoTypes::CDIT_attachmentData);
        CHECK(none.getAttachmentData() && !none.getAttachmentData()->isValid());
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- object properties
    void testObjectProperties()
    {
        std::printf("-- CuiIconManagerObjectProperties\n");
        CuiIconManagerObjectProperties p;
        CHECK(p.getDamageTaken() == -1 && p.getMaxHitpoints() == -1 && p.getCondition() == -1 && p.getCount() == -1 && p.getContent() == -1 && p.getContentMax() == -1);
        CHECK(p == CuiIconManagerObjectProperties());
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- the style tree
    void testInstall()
    {
        std::printf("-- CuiIconManager::install / style path tables\n");
        CuiIconManager::resetForTest();
        CHECK(!CuiIconManager::isInstalled());
        CuiIconManager::install();
        CHECK(CuiIconManager::isInstalled());

        CuiIconManager::setActiveStyleMap(0);
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_mood) == "/styles.icon.mood.");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_commands) == "/styles.icon.command.");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_def) == "default");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_fallback) == "/styles.icon.fallback");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_fallback_btn) == "/styles.icon.button.neutral.style");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_combat3) == "/styles.icon.button.combat3.style");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_object) == "/styles.icon.button.3d.style");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_inv) == "/styles.icon.button.inv.style");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_astromech) == "/styles.icon.droid.");
        CuiIconManager::setActiveStyleMap(1);
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_mood) == "/styles.space.icon.mood.");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_def) == "default");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_ui_btn) == "/styles.space.icon.button.ui.style");
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_astromech) == "/styles.space.icon.droid.");
        CuiIconManager::setActiveStyleMap(2);                                              // an unknown scene: every list is "default"
        CHECK(CuiIconManager::getStylePath(CuiIconManager::isl_ui) == "default");
        CuiIconManager::setActiveStyleMap(0);
        CHECK_EQ(CuiIconManager::getActiveStyleMapIndex(), 0);

        CHECK(CuiIconManager::getSocialCommand() == "CMD_clientSocial" && CuiIconManager::getMoodCommand() == "CMD_clientMood");
        CHECK(CuiIconManager::getFontPathLarge() == "default_16" && CuiIconManager::getFontPathSmall() == "default_12");

        // the eleven option flags
        CuiIconManager::setEntangleResistance(true);
        CuiIconManager::setToughness(true);
        CHECK(CuiIconManager::getEntangleResistance() && CuiIconManager::getToughness() && !CuiIconManager::getColdResist());
        CuiIconManager::setColdResist(true);
        CuiIconManager::setConductivity(true);
        CuiIconManager::setDecayResist(true);
        CuiIconManager::setFlavor(true);
        CuiIconManager::setHeatResist(true);
        CuiIconManager::setMalleability(true);
        CuiIconManager::setPotentialEnergy(true);
        CuiIconManager::setOverallQuality(true);
        CuiIconManager::setShockResistance(true);
        CHECK(CuiIconManager::getColdResist() && CuiIconManager::getConductivity() && CuiIconManager::getDecayResist() && CuiIconManager::getFlavor() &&
              CuiIconManager::getHeatResist() && CuiIconManager::getMalleability() && CuiIconManager::getPotentialEnergy() && CuiIconManager::getOverallQuality() &&
              CuiIconManager::getShockResistance());
        CuiIconManager::setEntangleResistance(false);
        CHECK(!CuiIconManager::getEntangleResistance());
        CuiIconManager::remove();
        CHECK(!CuiIconManager::isInstalled());
    }

    CuiDragInfo commandInfo(const char *cmd, const char *str)
    {
        CuiDragInfo info;
        info.type = CuiDragInfoTypes::CDIT_command;
        info.cmd = cmd;
        info.str = str;
        return info;
    }

    void testIconPaths()
    {
        std::printf("-- CuiIconManager::findIconPath / findButtonPath\n");
        CuiIconManager::resetForTest();
        CuiIconManager::install();
        ScriptedHost host;
        CuiIconHost::setHost(&host);
        host.socialIds["bow"] = 7;
        host.socialNames[7] = "bow";
        host.socialIds["ghost"] = 8;                      // an id without a name
        host.moods["happy"] = 3;
        host.moods["ghostly"] = 4;                        // an id without a canonical name
        host.moodNames[3] = "happy_canonical";
        host.commandGroups["force_push"] = Crc::normalizeAndCalculate("jedi");
        host.commandGroups["plain"] = Crc::normalizeAndCalculate("combat");
        host.combatCommands.insert("attack2");
        host.combatCommands.insert("kick3");
        host.combatCommands.insert("punch1");
        host.macroIcons["custom_macro_0001"] = "hammer";

        // objects have no icon path and the object button
        CuiDragInfo object;
        object.type = CuiDragInfoTypes::CDIT_object;
        CHECK(CuiIconManager::findIconPath(object).empty());
        CHECK(CuiIconManager::findButtonPath(object) == "/styles.icon.button.3d.style");
        CuiDragInfo none;
        CHECK(CuiIconManager::findIconPath(none).empty());
        CHECK(CuiIconManager::findButtonPath(none) == "/styles.icon.button.neutral.style");

        // a command with a name: the ui icon of the name
        CHECK(CuiIconManager::findIconPath(commandInfo("openInventory", "")) == "/styles.icon.ui.openInventory");
        CHECK(CuiIconManager::findButtonPath(commandInfo("openInventory", "ignored")) == "/styles.icon.button.ui.style");
        // without name and string
        CHECK(CuiIconManager::findIconPath(commandInfo("", "")).empty());
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "")) == "/styles.icon.button.neutral.style");
        // the string: a leading slash is dropped, the first token is the command
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/heal target")) == "/styles.icon.command.heal");
        CHECK(CuiIconManager::findIconPath(commandInfo("", "heal")) == "/styles.icon.command.heal");
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/")) == "/styles.icon.command.");
        // droid commands lose the key
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/droid+droidcommand_repair")) == "/styles.icon.droid.droidrepair");
        // jedi commands
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/force_push now")) == "/styles.icon.jedi.force_push");
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/plain")) == "/styles.icon.command.plain");
        // a social
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/bow")) == "/styles.icon.social.bow");
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "/bow")) == "/styles.icon.button.social.style");
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/ghost")).empty());            // "Unable to find social" -> nothing
        // moods
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/mood happy")) == "/styles.icon.mood.happy_canonical");
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/Mood NONE")) == "/styles.icon.mood.none");
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/mood ghostly")).empty());     // "Unable to find mood"
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/mood unknownmood")) == "/styles.icon.command.mood");   // falls through to the command lists
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/mood")) == "/styles.icon.command.mood");
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "/mood happy")) == "/styles.icon.button.social.style");
        // "/mood" alone: getFirstToken leaves endpos == npos, so the second call restarts at npos+1 == 0 and finds "mood" again -> social button
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "/mood")) == "/styles.icon.button.social.style");
        // ui actions
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/ui action toggleRadar now")) == "/styles.icon.ui.toggleRadar");
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/UI ACTION x y")) == "/styles.icon.ui.x");
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/ui action nospace")) == "/styles.icon.command.ui");   // warning, then the first token
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "/ui action toggleRadar")) == "/styles.icon.button.ui.style");
        // combat buttons by the last character of the first token
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "/attack2 now")) == "/styles.icon.button.combat2.style");
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "/kick3")) == "/styles.icon.button.combat3.style");
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "/punch1")) == "/styles.icon.button.combat1.style");
        CHECK(CuiIconManager::findButtonPath(commandInfo("", "/walk")) == "/styles.icon.button.neutral.style");

        // the space scene uses the space tables
        CuiIconManager::setActiveStyleMap(1);
        CHECK(CuiIconManager::findIconPath(commandInfo("", "/heal")) == "/styles.space.icon.command.heal");
        CHECK(CuiIconManager::findIconPath(commandInfo("x", "")) == "/styles.space.icon.ui.x");
        CuiIconManager::setActiveStyleMap(0);

        CuiIconHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- styles
    void testStyles()
    {
        std::printf("-- CuiIconManager::findIconImageStyle / findIcon / findButtonStyle / fallbacks\n");
        CuiIconManager::resetForTest();
        CuiIconManager::install();
        ScriptedHost host;
        CuiIconHost::setHost(&host);
        {
            Tree tree;
            UIImageStyle *heal = tree.add<UIImageStyle>("styles.icon.command", "heal");
            UIImageStyle *fallback = tree.add<UIImageStyle>("styles.icon", "fallback");
            UIImageStyle *openInv = tree.add<UIImageStyle>("styles.icon.ui", "openInventory");
            UIImageStyle *social = tree.add<UIImageStyle>("styles.icon.social", "bow");
            UIImageStyle *jedi = tree.add<UIImageStyle>("styles.icon.jedi", "force_push");
            tree.add<UIPage>("styles.icon.command", "notAStyle");
            UIButtonStyle *neutral = tree.add<UIButtonStyle>("styles.icon.button.neutral", "style");
            UIButtonStyle *uiButton = tree.add<UIButtonStyle>("styles.icon.button.ui", "style");
            UIButtonStyle *socialButton = tree.add<UIButtonStyle>("styles.icon.button.social", "style");
            UIButtonStyle *combat2 = tree.add<UIButtonStyle>("styles.icon.button.combat2", "style");

            // the first lookup finds the style, attaches it for the cache and caches it
            const CuiDragInfo healInfo = commandInfo("", "/heal now");
            CHECK(CuiIconManager::findIconImageStyle(healInfo) == heal);
            CHECK_EQ(CuiIconManager::getImageStyleCacheSize(), static_cast<size_t>(1));
            CHECK(CuiIconManager::findIconImageStyle(healInfo) == heal);                   // from the cache
            CHECK_EQ(CuiIconManager::getImageStyleCacheSize(), static_cast<size_t>(1));

            CHECK(CuiIconManager::findIcon("heal") == heal);                               // the search order: mood, social, ui, commands, jedi, state ...
            CHECK(CuiIconManager::findIcon("openInventory") == openInv);
            CHECK(CuiIconManager::findIcon("bow") == social);
            CHECK(CuiIconManager::findIcon("force_push") == jedi);
            CHECK(CuiIconManager::findIcon("nothing") == nullptr);
            CHECK(CuiIconManager::findIcon("notAStyle") == nullptr);                        // not an image style

            // a macro uses the icon of its macro data (its full path) and is not cached
            host.macroIcons["custom_macro_0001"] = "openInventory";
            CuiDragInfo macro;
            macro.type = CuiDragInfoTypes::CDIT_macro;
            macro.cmd = "custom_macro_0001";
            CHECK(CuiIconManager::findIconPath(macro) == "/styles.icon.ui.openInventory");
            CHECK(CuiIconManager::findIconImageStyle(macro) == openInv);
            CHECK_EQ(CuiIconManager::getImageStyleCacheSize(), static_cast<size_t>(1));
            host.macroIcons["custom_macro_0002"] = "nothing";
            macro.cmd = "custom_macro_0002";
            CHECK(CuiIconManager::findIconPath(macro).empty());
            macro.cmd = "no such macro";
            CHECK(CuiIconManager::findIconPath(macro).empty());

            // an unknown icon gives the fallback
            const CuiDragInfo missing = commandInfo("", "/doesNotExist");
            CHECK(CuiIconManager::getFallback() == fallback);
            CHECK(CuiIconManager::findIconImageStyle(missing) == fallback);
            CHECK_EQ(CuiIconManager::getImageStyleCacheSize(), static_cast<size_t>(2));
            CHECK(CuiIconManager::findIconImageStyle(missing) == fallback);

            // the root page can redirect an icon path: absolute, or replacing the part after the last dot
            tree.root->SetProperty(UILowerString("/styles.icon.command.alias"), UIUnicode::narrowToWide("/styles.icon.ui.openInventory"));
            CHECK(CuiIconManager::findIconImageStyle(commandInfo("", "/alias")) == openInv);
            tree.root->SetProperty(UILowerString("/styles.icon.command.relative"), UIUnicode::narrowToWide("heal"));
            CHECK(CuiIconManager::findIconImageStyle(commandInfo("", "/relative")) == heal);
            tree.root->SetProperty(UILowerString("/styles.icon.command.bad"), UIUnicode::narrowToWide(""));
            CHECK(CuiIconManager::findIconImageStyle(commandInfo("", "/bad")) == fallback);

            // the second scene has no styles: no fallback either, and the result NULL is cached
            const size_t sceneZeroSize = CuiIconManager::getImageStyleCacheSize();
            CuiIconManager::setActiveStyleMap(1);
            CHECK(CuiIconManager::getFallback() == nullptr);
            CHECK(CuiIconManager::findIconImageStyle(healInfo) == nullptr);
            CHECK_EQ(CuiIconManager::getImageStyleCacheSize(), static_cast<size_t>(1));
            CuiIconManager::setActiveStyleMap(0);
            CHECK_EQ(CuiIconManager::getImageStyleCacheSize(), sceneZeroSize);

            // buttons
            host.socialIds["bow"] = 7;
            host.combatCommands.insert("attack2");
            CHECK(CuiIconManager::getFallbackButton() == neutral);
            CHECK(CuiIconManager::findButtonStyle(commandInfo("openInventory", "")) == uiButton);
            CHECK_EQ(CuiIconManager::getButtonStyleCacheSize(), static_cast<size_t>(1));
            CHECK(CuiIconManager::findButtonStyle(commandInfo("openInventory", "")) == uiButton);
            CHECK(CuiIconManager::findButtonStyle(commandInfo("", "/bow")) == socialButton);
            CHECK(CuiIconManager::findButtonStyle(commandInfo("", "/walk")) == neutral);
            CHECK(CuiIconManager::findButtonStyle(commandInfo("", "/attack2")) == combat2);
            // kick3 is not a combat command for this host: no social, mood, ui action or combat match -> the neutral button (findButtonPath falls through to list 0xb)
            CHECK(CuiIconManager::findButtonStyle(commandInfo("", "/kick3")) == neutral);

            // remove() drops every cache
            CuiIconManager::remove();
            CHECK_EQ(CuiIconManager::getImageStyleCacheSize(), static_cast<size_t>(0));
            CHECK_EQ(CuiIconManager::getButtonStyleCacheSize(), static_cast<size_t>(0));
        }
        CuiIconHost::setHost(nullptr);
    }

    // ---------------------------------------------------------------------------------------------------------------------------------- object icons
    bool sameCalls(const std::vector<std::string> &got, const char *const *expected, size_t count)
    {
        if (got.size() != count)
            return false;
        for (size_t i = 0; i < count; ++i)
            if (got[i] != expected[i])
                return false;
        return true;
    }

    UIColor parsed(const char *text)
    {
        UIColor c;
        UIUtils::ParseColor(W(text), c);
        return c;
    }

    // TangibleObject::setCount only changes the count in single player; the server sets it otherwise
    void setCountSinglePlayer(TangibleObject &o, int count)
    {
        bool (*const saved)() = ClientObjectExternals::hooks().getSinglePlayer;
        ClientObjectExternals::hooks().getSinglePlayer = []() { return true; };
        o.setCount(count);
        ClientObjectExternals::hooks().getSinglePlayer = saved;
    }

    void testObjectIcons()
    {
        std::printf("-- CuiIconManager object icons: createObjectIcon / registerObjectIcon / update / unregister\n");
        CuiIconManager::resetForTest();
        CuiIconManager::install();
        ScriptedHost host;
        CuiIconHost::setHost(&host);
        {
            Tree tree;
            tree.add<UIButtonStyle>("styles.icon.button.inv", "style");   // applied to every new object icon (list 0x12)

            // updateColors: the default palette is the one the root page names; missing entries fall back to yellow / cyan / green / red
            UIPalette *pal = new UIPalette;
            pal->SetName("pal");
            tree.root->AddChild(pal);
            tree.root->SetProperty(UILowerString("palette"), W("/pal"));
            pal->SetProperty(UILowerString("text1"), W("#102030"));
            pal->SetProperty(UILowerString("equipped"), W("#405060"));
            CuiIconManager::updateColors();
            CHECK(CuiIconManager::getTextColorNormal() == parsed("#102030"));
            CHECK(CuiIconManager::getTextColorMagic() == UIColor(0xff, 0xff, 0x00));   // 0xff00ffff

            // createObjectIcon: no viewer from the host -> NULL
            TangibleObject *obj = new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/test/shared_icon_unit.iff"));
            obj->setNetworkId(NetworkId(31337));
            CHECK(CuiIconManager::createObjectIcon(*static_cast<Object *>(obj), "GameObject") == nullptr);
            CHECK_EQ(host.createCount, 1);

            RecordingViewer *viewer = new RecordingViewer;
            viewer->Attach(nullptr);
            host.created = viewer;
            CHECK(CuiIconManager::createObjectIcon(*static_cast<Object *>(obj), "GameObject") == viewer);
            UIString value;
            CHECK(viewer->GetProperty(UILowerString("DragType"), value) && value == W("GameObject"));
            CHECK(viewer->GetProperty(UILowerString("TextStyleBottom"), value) && value == W("default_12"));
            CHECK(viewer->GetProperty(UILowerString("TextStyleTop"), value) && value == W("default_12"));
            CHECK(!viewer->GetProperty(UILowerString("LightAmbientColor"), value));                             // not a sprite appearance
            CHECK(viewer->GetBackgroundTint() == UIColor::white);
            CHECK(viewer->object == obj);
            CHECK(viewer->pitch == 0.4f && viewer->rotateSpeed == 0.0f && viewer->lodBias == 2.0f);
            static const char *const kViewerCalls[] = { "alter:0", "addObject", "pitch", "lookAtCenter:1", "dragYaw:0", "paused:0", "rotate", "lodBias",
                                                        "forceTarget:1", "zoomOutOnly:1", "transformToObj:1", "lodBiasOverride:0", "drawName:1", "customDrag" };
            CHECK(sameCalls(viewer->calls, kViewerCalls, sizeof(kViewerCalls) / sizeof(kViewerCalls[0])));
            RecordingViewer *dragger = dynamic_cast<RecordingViewer *>(viewer->customDragWidget);
            CHECK(dragger != nullptr);
            if (dragger)
            {
                CHECK(dragger->GetName() == "Dragger" && dragger->object == obj);
                CHECK(dragger->GetSize().x == 64 && dragger->GetSize().y == 64);
                static const char *const kDraggerCalls[] = { "alter:0", "addObject", "paused:0", "forceTarget:1", "zoomOutOnly:1", "transformToObj:1" };
                CHECK(sameCalls(dragger->calls, kDraggerCalls, sizeof(kDraggerCalls) / sizeof(kDraggerCalls[0])));
            }

            // without a drag type: no DragType property and no drag widget; the rotate preference and the sprite light; the ClientObject form names the icon
            RecordingViewer *plain = new RecordingViewer;
            plain->Attach(nullptr);
            host.created = plain;
            host.rotate = true;
            host.spriteAppearance = true;
            CHECK(CuiIconManager::createObjectIcon(*obj, nullptr) == plain);
            CHECK(!plain->GetProperty(UILowerString("DragType"), value));
            CHECK(plain->customDragWidget == nullptr && plain->rotateSpeed == 1.0f);
            CHECK(plain->GetProperty(UILowerString("LightAmbientColor"), value) && value == W("#ffffff"));
            CHECK(plain->GetName() == std::string("IV_") + Unicode::wideToNarrow(obj->getLocalizedName()));
            host.rotate = false;
            host.spriteAppearance = false;

            // registerObjectIcon attaches the viewer; unregisterObjectIcon removes every entry of it and detaches each time
            const int refs = viewer->GetRefCount();
            TextCallback callback;
            CuiIconManager::registerObjectIcon(*viewer, &callback, true);
            CHECK_EQ(CuiIconManager::getRegisteredIconCount(), static_cast<size_t>(1));
            CHECK_EQ(static_cast<int>(viewer->GetRefCount()), refs + 1);

            // update: nothing without a player
            CuiIconManager::update(0.0f);
            CHECK(viewer->textSets[0] == 0 && viewer->textSets[1] == 0 && viewer->cursorSets == 0);

            TangibleObject *player = new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/test/shared_icon_player.iff"));
            player->setNetworkId(NetworkId(31338));
            host.player = player;
            setCountSinglePlayer(*obj, 5);
            CHECK_EQ(obj->getCount(), 5);
            ScriptedHost::Description d;
            d.ok = true;
            d.header = W("Head");
            d.desc = W("Desc");
            d.attribs = W("Attr");
            host.descriptions[31337] = d;

            // the first update: the count in the top right corner, the (empty) insured text, the normal background, the tooltip and the cursor
            CuiIconManager::update(0.0f);
            CHECK_EQ(viewer->textSets[0], 1);
            CHECK(viewer->shown[0] == W("5") && viewer->shownColor[0] == parsed("#102030"));
            CHECK_EQ(viewer->textSets[1], 1);
            CHECK(viewer->shown[1].empty() && viewer->shownColor[1] == UIColor(0x00, 0xff, 0xff));   // textInsured falls back to 0xffffff00
            CHECK(viewer->GetBackgroundOpacity() == 0.0f && viewer->GetBackgroundTint() == UIColor::white);
            CHECK(viewer->GetLocalTooltip() == W("Head\nAttr[cb]"));                               // header, newline, attributes, then the callback
            CHECK_EQ(callback.tooltips, 1);
            CHECK_EQ(viewer->cursorSets, 1);
            CHECK_EQ(callback.cursors, 1);

            // nothing changed: no text, tooltip or cursor work
            CuiIconManager::update(0.0f);
            CHECK(viewer->textSets[0] == 1 && viewer->textSets[1] == 1 && viewer->cursorSets == 1 && callback.tooltips == 1);

            // 1500 -> "1k"; insured (condition bit 2) -> "(i)"
            setCountSinglePlayer(*obj, 1500);
            obj->setCondition(4);
            CuiIconManager::update(0.0f);
            CHECK(viewer->textSets[0] == 2 && viewer->shown[0] == W("1k"));
            CHECK(viewer->textSets[1] == 2 && viewer->shown[1] == W("(i)"));
            CuiIconManager::update(0.0f);
            CHECK(viewer->textSets[0] == 2 && viewer->textSets[1] == 2);
            obj->clearCondition(4);
            CuiIconManager::update(0.0f);
            CHECK(viewer->textSets[1] == 3 && viewer->shown[1].empty());
            CHECK_EQ(viewer->cursorSets, 1);                                                      // count / condition changes do not touch the cursor

            // a damage change recomputes the background and the cursor; damage >= max hit points of an object whose type cannot be disabled stays normal
            obj->setDamageTaken(1);
            CuiIconManager::update(0.0f);
            CHECK_EQ(viewer->cursorSets, 2);
            CHECK(viewer->GetBackgroundTint() == UIColor::white && viewer->GetBackgroundOpacity() == 0.0f);

            // an object the player holds gets the equipped background (opacity 0.8, the "equipped" colour); the background is recomputed on a damage change
            TangibleObject *held = new TangibleObject(new ClientTangibleObjectTemplate("object/tangible/test/shared_icon_held.iff"));
            held->setNetworkId(NetworkId(31339));
            CHECK(held->getContainedByProperty() == nullptr);
            if (!held->getContainedByProperty())
                held->addProperty(*new ContainedByProperty(*held, player));
            RecordingViewer *heldViewer = new RecordingViewer;
            heldViewer->Attach(nullptr);
            heldViewer->addObject(*held);
            CuiIconManager::registerObjectIcon(*heldViewer, nullptr, false);
            CuiIconManager::update(0.0f);
            CHECK(std::fabs(heldViewer->GetBackgroundOpacity() - 0.8f) < 0.01f);
            CHECK(heldViewer->GetBackgroundTint() == parsed("#405060"));
            CHECK_EQ(heldViewer->cursorSets, 1);
            CHECK(heldViewer->GetLocalTooltip().empty());   // no description for this id
            CHECK(std::find(host.log.begin(), host.log.end(), std::string("describe:full")) != host.log.end());   // registered with minimalTooltip false

            // unregisterIconsForPage: the registered viewers among the children of a page
            UIPage *page = new UIPage;
            page->SetName("icons");
            page->Attach(nullptr);
            page->AddChild(heldViewer);
            CuiIconManager::unregisterIconsForPage(*page);
            CHECK_EQ(CuiIconManager::getRegisteredIconCount(), static_cast<size_t>(1));

            // registering twice gives two entries; unregister removes both and detaches twice
            CuiIconManager::registerObjectIcon(*viewer, nullptr, true);
            CHECK_EQ(CuiIconManager::getRegisteredIconCount(), static_cast<size_t>(2));
            CHECK_EQ(static_cast<int>(viewer->GetRefCount()), refs + 2);
            CuiIconManager::unregisterObjectIcon(*viewer);
            CHECK_EQ(CuiIconManager::getRegisteredIconCount(), static_cast<size_t>(0));
            CHECK_EQ(static_cast<int>(viewer->GetRefCount()), refs);
        }
        CuiIconHost::setHost(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();   // the foundation services the libraries use
    PerThreadData::threadInstall();
    CurrentUserOptionManager::install();   // CuiIconManager::install registers its eleven options (the original installs the manager first)
    setupObjects();
    testDragTypes();
    testSetFromWidget();
    testSetWidget();
    testOrdering();
    testAttachment();
    testObjectProperties();
    testInstall();
    testIconPaths();
    testStyles();
    testObjectIcons();
    std::printf("%d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
