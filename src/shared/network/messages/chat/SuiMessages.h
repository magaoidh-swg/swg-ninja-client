// SuiMessages.h -- the SUI (server user interface) network messages, SuiEventNotification and VerifyPlayerNameResponseMessage.
//
// Same conventions as ChatMessages.h (wire = u16 memberCount, u32 Crc(name), members; the offsets are those of the original object).
//
// Two generations of SUI messages coexist in this client:
//   * SuiCreatePageMessage / SuiUpdatePageMessage  -- one AutoDeltaVariable<SuiPageData> member (the page description is a
//     list of SuiCommands); these are plain GameNetworkMessages.
//   * SUIMessage and its subclasses SuiCreatePage / SuiClosedOk / SuiForceClosePage / SuiSetProperty -- an older, per-widget
//     protocol: SUIMessage is a GameNetworkMessage with ONE extra i32 member (+0x38, default -1) and the message name passed
//     in by the subclass; the subclasses add their members after it.
//
// SUIMessage
//                  ctor(const char *name).  +0x38 AutoVariable<i32> pageId (the name is a guess: the only use of the value is by
//                  the subclasses' owner), initialised to -1 by the ctor.
// SuiCreatePage
//                  members after SUIMessage's: +0x40 std::string pageName, +0x50 AutoArray<Command> commands (element = 16 bytes
//                  {u32 type; vector<Unicode> parameters}: wire u32 type, u32 count, count Unicode), +0x60 NetworkId
//                  associatedObject, +0x70 float maxRangeFromObject (default 32.0f).
// SuiClosedOk
//                  wire order: +0x50 Unicode text FIRST, then +0x40 AutoArray<Property> (element = 36 bytes
//                  {std::string widget; std::string property; Unicode value}).
// SuiForceClosePage
//                  no members beyond SUIMessage's.
// SuiSetProperty
//                  +0x40 std::string widget, +0x50 std::string property, +0x60 Unicode value.
// SuiCreatePageMessage, SuiUpdatePageMessage
//                  +0x38 AutoDeltaVariable<SuiPageData> (pack = SuiPageData::put, unpack = SuiPageData::get then clearDelta);
//                  the two messages differ only in the name ("SuiCreatePageMessage" / "SuiUpdatePageMessage").
// SuiEventNotification
//                  +0x38 AutoDeltaVariable<i32> pageId, +0x4C AutoDeltaVariable<i32> subscribedEventIndex, +0x60
//                  AutoDeltaVector<Unicode> subscribedProperties; build ctor (pageId, eventIndex, reserveCount) reserves the
//                  vector when reserveCount > 0; the unpack ctor initialises both ints to -1.
// VerifyPlayerNameResponseMessage
//                  +0x38 bool valid, +0x40 Unicode playerName.
//
// SuiPageData / SuiCommand (sharedGame in the original; the full classes are src/shared/game/packaging/SuiPageData.h and SuiCommand.h): only the
// WIRE form is needed here.  It lives in namespace SuiWire so that it cannot clash with the full classes:
//   SuiPageData::put / get:  i32 pageId, std::string pageName, u32 commandCount + commands (element 28
//   bytes), NetworkId associatedObjectId, float maxRangeFromObject, NetworkId (put writes NetworkId::cms_invalid,
//   get reads and discards it).
//   SuiCommand::put / get:  u8 type (stored as a 32-bit enum), u32 count + Unicode strings (wide
//   parameters), u32 count + std::strings (narrow parameters).
#ifndef SWG_NETWORK_MESSAGES_CHAT_SUIMESSAGES_H
#define SWG_NETWORK_MESSAGES_CHAT_SUIMESSAGES_H

#include "AutoDeltaByteStream.h"
#include "AutoDeltaVector.h"
#include "GameNetworkMessage.h"

#include <cstdint>
#include <string>
#include <vector>

namespace SuiWire
{
    struct Command
    {
        uint32_t type = 0;                       // SuiCommand::Type, one byte on the wire
        std::vector<std::u16string> wide;        // parameters (Unicode)
        std::vector<std::string> narrow;         // parameters (std::string)
        bool operator==(const Command &o) const { return type == o.type && wide == o.wide && narrow == o.narrow; }
    };
    void put(Archive::ByteStream &target, const Command &v);
    void get(Archive::ReadIterator &source, Command &v);

    struct PageData
    {
        int32_t pageId = 0;
        std::string pageName;
        std::vector<Command> commands;
        int64_t associatedObjectId = 0;
        float maxRangeFromObject = 0;
        bool operator==(const PageData &o) const
        {
            return pageId == o.pageId && pageName == o.pageName && commands == o.commands && associatedObjectId == o.associatedObjectId &&
                   maxRangeFromObject == o.maxRangeFromObject;
        }
        bool operator!=(const PageData &o) const { return !(*this == o); }
    };
    void put(Archive::ByteStream &target, const PageData &v);
    void get(Archive::ReadIterator &source, PageData &v);
}

// element of SuiCreatePage's command array
struct SuiCreatePageCommand
{
    uint32_t type = 0;
    std::vector<std::u16string> parameters;
};
void put(Archive::ByteStream &target, const SuiCreatePageCommand &v);
void get(Archive::ReadIterator &source, SuiCreatePageCommand &v);

// element of SuiClosedOk's property array
struct SuiClosedOkProperty
{
    std::string widget;
    std::string property;
    std::u16string value;
};
void put(Archive::ByteStream &target, const SuiClosedOkProperty &v);
void get(Archive::ReadIterator &source, SuiClosedOkProperty &v);

// ---------------------------------------------------------------------------------------------------------------------
class SUIMessage : public GameNetworkMessage
{
public:
    explicit SUIMessage(const char *messageName) : GameNetworkMessage(messageName), m_pageId(-1) { addVariable(m_pageId); }
    int32_t getPageId() const { return m_pageId.get(); }
    void setPageId(int32_t v) { m_pageId.set(v); }

private:
    Archive::AutoVariable<int32_t> m_pageId;
};

class SuiCreatePage : public SUIMessage
{
public:
    static constexpr const char *kMessageName = "SuiCreatePage";
    SuiCreatePage() : SUIMessage(kMessageName), m_maxRangeFromObject(32.0f) { init(); }
    explicit SuiCreatePage(Archive::ReadIterator &source) : SUIMessage(kMessageName), m_maxRangeFromObject(32.0f)
    {
        init();
        unpack(source);
    }
    const std::string &getPageName() const { return m_pageName.get(); }
    void setPageName(const std::string &v) { m_pageName.set(v); }
    const std::vector<SuiCreatePageCommand> &getCommands() const { return m_commands.get(); }
    void setCommands(const std::vector<SuiCreatePageCommand> &v) { m_commands.set(v); }
    int64_t getAssociatedObjectId() const { return m_associatedObjectId.get(); }
    void setAssociatedObjectId(int64_t v) { m_associatedObjectId.set(v); }
    float getMaxRangeFromObject() const { return m_maxRangeFromObject.get(); }
    void setMaxRangeFromObject(float v) { m_maxRangeFromObject.set(v); }

private:
    void init()
    {
        addVariable(m_pageName);
        addVariable(m_commands);
        addVariable(m_associatedObjectId);
        addVariable(m_maxRangeFromObject);
    }
    Archive::AutoVariable<std::string> m_pageName;
    Archive::AutoArray<SuiCreatePageCommand> m_commands;
    Archive::AutoVariable<int64_t> m_associatedObjectId;
    Archive::AutoVariable<float> m_maxRangeFromObject;
};

class SuiClosedOk : public SUIMessage
{
public:
    static constexpr const char *kMessageName = "SuiClosedOk";
    SuiClosedOk() : SUIMessage(kMessageName) { init(); }
    explicit SuiClosedOk(Archive::ReadIterator &source) : SUIMessage(kMessageName)
    {
        init();
        unpack(source);
    }
    const std::u16string &getText() const { return m_text.get(); }
    void setText(const std::u16string &v) { m_text.set(v); }
    const std::vector<SuiClosedOkProperty> &getProperties() const { return m_properties.get(); }
    void setProperties(const std::vector<SuiClosedOkProperty> &v) { m_properties.set(v); }

private:
    // wire order: Unicode first, then the array (despite the layout)
    void init()
    {
        addVariable(m_text);
        addVariable(m_properties);
    }
    Archive::AutoArray<SuiClosedOkProperty> m_properties;
    Archive::AutoVariable<std::u16string> m_text;
};

class SuiForceClosePage : public SUIMessage
{
public:
    static constexpr const char *kMessageName = "SuiForceClosePage";
    SuiForceClosePage() : SUIMessage(kMessageName) {}
    explicit SuiForceClosePage(Archive::ReadIterator &source) : SUIMessage(kMessageName) { unpack(source); }
};

class SuiSetProperty : public SUIMessage
{
public:
    static constexpr const char *kMessageName = "SuiSetProperty";
    SuiSetProperty() : SUIMessage(kMessageName) { init(); }
    explicit SuiSetProperty(Archive::ReadIterator &source) : SUIMessage(kMessageName)
    {
        init();
        unpack(source);
    }
    const std::string &getWidget() const { return m_widget.get(); }
    void setWidget(const std::string &v) { m_widget.set(v); }
    const std::string &getProperty() const { return m_property.get(); }
    void setProperty(const std::string &v) { m_property.set(v); }
    const std::u16string &getValue() const { return m_value.get(); }
    void setValue(const std::u16string &v) { m_value.set(v); }

private:
    void init()
    {
        addVariable(m_widget);
        addVariable(m_property);
        addVariable(m_value);
    }
    Archive::AutoVariable<std::string> m_widget, m_property;
    Archive::AutoVariable<std::u16string> m_value;
};

// ---------------------------------------------------------------------------------------------------------------------
class SuiPageMessage : public GameNetworkMessage
{
public:
    const SuiWire::PageData &getPageData() const { return m_pageData.get(); }

protected:
    SuiPageMessage(const char *name, const SuiWire::PageData &pageData) : GameNetworkMessage(name), m_pageData(pageData) { addVariable(m_pageData); }
    SuiPageMessage(const char *name, Archive::ReadIterator &source) : GameNetworkMessage(name), m_pageData()
    {
        addVariable(m_pageData);
        unpack(source);
    }

private:
    Archive::AutoDeltaVariable<SuiWire::PageData> m_pageData;
};

class SuiCreatePageMessage : public SuiPageMessage
{
public:
    static constexpr const char *kMessageName = "SuiCreatePageMessage";
    explicit SuiCreatePageMessage(const SuiWire::PageData &pageData) : SuiPageMessage(kMessageName, pageData) {}
    explicit SuiCreatePageMessage(Archive::ReadIterator &source) : SuiPageMessage(kMessageName, source) {}
};

class SuiUpdatePageMessage : public SuiPageMessage
{
public:
    static constexpr const char *kMessageName = "SuiUpdatePageMessage";
    explicit SuiUpdatePageMessage(const SuiWire::PageData &pageData) : SuiPageMessage(kMessageName, pageData) {}
    explicit SuiUpdatePageMessage(Archive::ReadIterator &source) : SuiPageMessage(kMessageName, source) {}
};

class SuiEventNotification : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "SuiEventNotification";
    SuiEventNotification(int32_t pageId, int32_t subscribedEventIndex, int32_t reservePropertyCount);
    explicit SuiEventNotification(Archive::ReadIterator &source);
    int32_t getPageId() const { return m_pageId.get(); }
    int32_t getSubscribedEventIndex() const { return m_subscribedEventIndex.get(); }
    int32_t getPropertyCount() const { return static_cast<int32_t>(m_subscribedProperties.size()); }
    const std::u16string &getProperty(int32_t index) const { return m_subscribedProperties.get(static_cast<unsigned int>(index)); }
    void addSubscribedProperty(const std::u16string &value) { m_subscribedProperties.push_back(value); }

private:
    Archive::AutoDeltaVariable<int32_t> m_pageId;
    Archive::AutoDeltaVariable<int32_t> m_subscribedEventIndex;
    Archive::AutoDeltaVector<std::u16string> m_subscribedProperties;
};

class VerifyPlayerNameResponseMessage : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "VerifyPlayerNameResponseMessage";
    VerifyPlayerNameResponseMessage(bool valid, const std::u16string &playerName) : GameNetworkMessage(kMessageName), m_valid(valid), m_playerName(playerName) { init(); }
    explicit VerifyPlayerNameResponseMessage(Archive::ReadIterator &source) : GameNetworkMessage(kMessageName), m_valid(false)
    {
        init();
        unpack(source);
    }
    bool isValid() const { return m_valid.get(); }
    const std::u16string &getPlayerName() const { return m_playerName.get(); }

private:
    void init()
    {
        addVariable(m_valid);
        addVariable(m_playerName);
    }
    Archive::AutoVariable<bool> m_valid;
    Archive::AutoVariable<std::u16string> m_playerName;
};

#endif
