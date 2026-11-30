// W1904Support.h -- TEST-ONLY helpers of the consent tests: the wire writers of the consent messages and the synthetic "/PDA.Consent" page tree.
//
// The writers follow the layouts of the original client: Core3 has no ConsentRequestMessage / ConsentResponseMessage
// at all -- its medic, image designer and group requests go through SUI message boxes and the command queue -- so these bytes are written in the archive layout
// of the members (Archive::put of a ProsePackage / StringId / ProsePackageParticipant, GameNetworkMessage's operand count and crc), independent of
// the client's message classes.  The message crcs are the crcs of the message names, e.g. "ConsentRequestMessage" 0x99dcb094 (the same value is in
// the receiver table of the original, OriginalMessageReceivers.inc).
#ifndef SWG_TESTS_W19_04_SUPPORT_H
#define SWG_TESTS_W19_04_SUPPORT_H

#include "W821Support.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "UIFontCharacter.h"
#include "UITextStyle.h"
#include "UITextbox.h"
#include "UITextboxStyle.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace W1904
{
    inline std::string N(const Unicode::String &s) { return Unicode::wideToNarrow(s); }
    inline Unicode::String W(const std::string &s) { return Unicode::narrowToWide(s); }

    // little endian writer of the archive primitives: u16 length + bytes for a std::string, u32 length + u16s for a Unicode string
    class Writer
    {
    public:
        void u8(uint32_t v) { m_bytes.push_back(static_cast<uint8_t>(v)); }
        void u16(uint32_t v) { u8(v & 0xff); u8((v >> 8) & 0xff); }
        void u32(uint32_t v) { u16(v & 0xffff); u16(v >> 16); }
        void u64(uint64_t v) { u32(static_cast<uint32_t>(v)); u32(static_cast<uint32_t>(v >> 32)); }
        void ascii(const std::string &s)
        {
            u16(static_cast<uint32_t>(s.size()));
            m_bytes.insert(m_bytes.end(), s.begin(), s.end());
        }
        void unicode(const std::string &s)
        {
            u32(static_cast<uint32_t>(s.size()));
            for (size_t i = 0; i < s.size(); ++i)
                u16(static_cast<uint8_t>(s[i]));
        }
        const std::vector<uint8_t> &bytes() const { return m_bytes; }

    private:
        std::vector<uint8_t> m_bytes;
    };

    // Archive::put(StringId): the table (u16 length), the u32 text index, the text
    inline void stringId(Writer &w, const std::string &table, const std::string &text)
    {
        w.ascii(table);
        w.u32(0);
        w.ascii(text);
    }

    // Archive::put(ProsePackageParticipant): the NetworkId, the StringId, the Unicode string
    inline void participant(Writer &w, uint64_t id, const std::string &table, const std::string &text, const std::string &str)
    {
        w.u64(id);
        stringId(w, table, text);
        w.unicode(str);
    }

    struct ProseSpec
    {
        std::string table, text;
        uint64_t actorId = 0, targetId = 0, otherId = 0;
        std::string actorStr, targetStr, otherStr;
        int32_t digitInteger = 0;
        float digitFloat = 0.0f;
        bool complexGrammar = false;
    };

    // the ConsentRequestMessage: u16 3 operands (the type, the question, the id), the crc, the ProsePackage, the request id (u32)
    inline std::vector<uint8_t> consentRequest(const ProseSpec &prose, int32_t requestId)
    {
        Writer w;
        w.u16(3);
        w.u32(0x99DCB094u);
        stringId(w, prose.table, prose.text);
        participant(w, prose.actorId, "", "", prose.actorStr);
        participant(w, prose.targetId, "", "", prose.targetStr);
        participant(w, prose.otherId, "", "", prose.otherStr);
        w.u32(static_cast<uint32_t>(prose.digitInteger));
        uint32_t bits = 0;
        std::memcpy(&bits, &prose.digitFloat, sizeof(bits));
        w.u32(bits);
        w.u8(prose.complexGrammar ? 1 : 0);
        w.u32(static_cast<uint32_t>(requestId));
        return w.bytes();
    }

    // the ConsentResponseMessage the client sends: u16 4 operands, the crc, the player's network id (u64), the request id (u32), the answer (u8)
    inline std::vector<uint8_t> consentResponse(uint64_t playerId, int32_t requestId, bool accepted)
    {
        Writer w;
        w.u16(4);
        w.u32(0x6FC16AE8u);
        w.u64(playerId);
        w.u32(static_cast<uint32_t>(requestId));
        w.u8(accepted ? 1 : 0);
        return w.bytes();
    }

    // a workspace that records what CuiConsentManager asks of it (CuiWorkspaceHost: addMediator joins the window and records it, autoPositionMovingRect records the rect)
    struct PlacementCall
    {
        UIRect rect;
        bool squash;
    };
    class FakeWorkspace : public CuiWorkspaceHost
    {
    public:
        explicit FakeWorkspace(UIPage &page) : m_page(page) {}
        virtual bool getEnabled() const { return true; }
        virtual void updateGlow() {}
        virtual bool hasMediator(const CuiMediator &mediator) const
        {
            for (size_t i = 0; i < added.size(); ++i)
                if (added[i] == &mediator)
                    return true;
            return false;
        }
        virtual void addMediator(CuiMediator &mediator)
        {
            added.push_back(&mediator);
            mediator.setContainingWorkspace(this);                                 // what CuiWorkspace::addMediator does first
        }
        virtual void focusMediator(CuiMediator &, bool) {}
        virtual void close(CuiMediator &) {}
        virtual void iconify(CuiMediator &) {}
        virtual void maximize(CuiMediator &) {}
        virtual void restore(CuiMediator &) {}
        virtual UIPage &getPage() { return m_page; }
        virtual CuiMediator *findMediatorByType(const std::type_info &) { return nullptr; }
        virtual void autoPositionMovingRect(UIWidget &, const UIRect &rect, bool squash)
        {
            PlacementCall call = { rect, squash };
            placements.push_back(call);
        }
        std::vector<CuiMediator *> added;
        std::vector<PlacementCall> placements;

    private:
        UIPage &m_page;
    };

    // a text box style (the real pages give their text boxes one; UITextbox's caret code measures text with it): a synthetic 12 pixel font like the one of tests/ui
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
                g->SetProperty(UILowerString("Code"), W(std::to_string(c)));
                g->SetProperty(UILowerString("Advance"), W(std::to_string(5 + (c * 7) % 6)));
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

    // the UI tree the consent windows are copied from: "/PDA.Consent" below the root, and the page of the game workspace.  The CodeData names are the ones CuiConsent
    // looks up ("text", "buttonYes", "buttonNo")
    inline const char *consentDocument()
    {
        return "<Page Name='Root' Size='800,600'>"
               "<Page Name='PDA' Size='800,600'>"
               "<Page Name='Consent' Size='300,120' Location='0,0'>"
               "<Data Name='CodeData' text='text' buttonYes='buttonYes' buttonNo='buttonNo'/>"
               "<Text Name='text' Size='280,60'/><Button Name='buttonYes'/><Button Name='buttonNo'/>"
               "</Page></Page>"
               "<Page Name='Workspace' Size='800,600'/>"
               "</Page>";
    }

    inline UIPage *loadConsentTree()
    {
        W821::Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(consentDocument(), tops) || tops.empty())
            return nullptr;
        tops.front()->Link();
        return dynamic_cast<UIPage *>(tops.front());
    }
}

#endif
