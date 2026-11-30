// w18_01_chat_colors_test -- SwgCuiOptChatColors, the chat colour pane of the options window, on a page with the CodeData names of the
// real pane and the palette file the original fetches ("palette/ui.pal", served from memory in the RIFF 'PAL ' layout).
//
//   * the constructor: the colour picker over "colorPicker" with the palette's entries (16 columns, the self-sizing cells), the three lists filled from
//     ClientTextManager's colour tables (game text, words, sentences) -- each row the colour code followed by the text;
//   * update: a swatch the player picks colours the selected row (the colour code of the palette entry in front of the printable text) and the table;
//   * OnButtonPressed: a new word gets a row, a known one is recoloured in place, the text box is emptied and the two buttons disabled; a known
//     SENTENCE is recoloured in the table while the row is looked up in the WORDS list (the 2005 quirk: the sentence row keeps its old colour); Remove drops the selected
//     word / sentence from the list and the table;
//   * OnGenericSelectionChanged / OnTextboxChanged: the enabled states of the buttons.
#include "TestHarness.h"

#include "ClientTextManager.h"
#include "Colors.h"
#include "CuiColorPicker.h"
#include "CuiDialogsHost.h"
#include "CuiMediator.h"
#include "Fatal.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "PerThreadData.h"
#include "SwgCuiOptPanes.h"
#include "TextIterator.h"
#include "UIButton.h"
#include "UIData.h"
#include "UIDataSource.h"
#include "UIList.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIVolumePage.h"
#include "UnicodeUtils.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace
{
    Unicode::String W(const std::string &s) { return Unicode::narrowToWide(s); }
    std::string N(const UIString &s) { return Unicode::wideToNarrow(Unicode::String(s.begin(), s.end())); }

    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("Text", &m_text);
            AddToken("Textbox", &m_textbox);
            AddToken("Button", &m_button);
            AddToken("List", &m_list);
            AddToken("VolumePage", &m_volume);
            AddToken("DataSource", &m_source);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UITextbox> m_textbox;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIList> m_list;
        UIStandardLoader<UIVolumePage> m_volume;
        UIStandardLoader<UIDataSource> m_source;
    };

    const char *const kDoc =
        "<Page Name='top' Size='800,600'><Page Name='chatColors' Size='600,400'>"
        "<Data Name='CodeData' listFight='listFight' buttonHighlightWord='buttonWord' buttonHighlightSentence='buttonSentence' buttonHighlightRemove='buttonRemove' "
        "listWords='listWords' listSentences='listSentences' texthighlight='textHighlight' colorPicker='colorPicker'/>"
        "<List Name='listFight' Size='200,100' DataSource='dsFight'/><List Name='listWords' Size='200,100' DataSource='dsWords'/>"
        "<List Name='listSentences' Size='200,100' DataSource='dsSentences'/><DataSource Name='dsFight'/><DataSource Name='dsWords'/><DataSource Name='dsSentences'/>"
        "<Button Name='buttonWord'/><Button Name='buttonSentence'/><Button Name='buttonRemove'/><Textbox Name='textHighlight' Size='200,20'/>"
        "<Page Name='colorPicker' Size='200,200'><Data Name='CodeData' volumePage='swatches' text='caption'/>"
        "<VolumePage Name='swatches' Size='200,180' CellSize='10,10'/><Text Name='caption' Size='200,20'/></Page>"
        "</Page></Page>";

    // palette/ui.pal: 'RIFF' u32 size 'PAL ' 'data' u32 size, u8 0, u8 3, u16 count, then R, G, B, flags per entry (little endian)
    std::vector<uint8_t> paletteFile(const std::vector<PackedRgb> &colors)
    {
        std::vector<uint8_t> v;
        const auto put32 = [&v](uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i))); };
        const uint32_t count = static_cast<uint32_t>(colors.size());
        v.insert(v.end(), { 'R', 'I', 'F', 'F' });
        put32(count * 4 + 4 + 12);
        v.insert(v.end(), { 'P', 'A', 'L', ' ', 'd', 'a', 't', 'a' });
        put32(count * 4 + 4);
        v.push_back(0);
        v.push_back(3);
        v.push_back(static_cast<uint8_t>(count & 0xff));
        v.push_back(static_cast<uint8_t>(count >> 8));
        for (size_t i = 0; i < colors.size(); ++i)
        {
            v.push_back(colors[i].r);
            v.push_back(colors[i].g);
            v.push_back(colors[i].b);
            v.push_back(0);
        }
        return v;
    }
    std::map<std::string, std::vector<uint8_t>> g_files;

    // the UIVolumePage calls of the production dialogs host (cuiGame/hosts DialogsScreenHost, vtable +0x50 / +0x68)
    class VolumePageHost : public CuiDialogsHost
    {
    public:
        int volumePageGetSelectedIndex(UIWidget &w) override { UIVolumePage *const v = dynamic_cast<UIVolumePage *>(&w); return v ? v->GetLastSelectedIndex() : -1; }
        void volumePageSetSelectedIndex(UIWidget &w, int index) override { if (UIVolumePage *const v = dynamic_cast<UIVolumePage *>(&w)) v->SetSelectionIndex(index); }
        void volumePageSetCellSize(UIWidget &w, const UISize &s) override { if (UIVolumePage *const v = dynamic_cast<UIVolumePage *>(&w)) v->SetCellSize(s); }
        void volumePageSetCellPadding(UIWidget &w, const UISize &s) override { if (UIVolumePage *const v = dynamic_cast<UIVolumePage *>(&w)) v->SetCellPadding(s); }
        void volumePageGetItems(UIWidget &w, std::vector<UIWidget *> &out) override
        {
            out.clear();
            UIBaseObject::UIObjectList children;
            w.GetChildren(children);
            for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
                if (UIWidget *const widget = dynamic_cast<UIWidget *>(*i))
                    out.push_back(widget);
        }
        void volumePageUpdateLayout(UIWidget &w) override { w.Link(); }
    };

    // no player: ClientTextManager writes no profile file (answers an empty name)
    class NoPlayerHost : public ClientTextManager::Host
    {
    public:
        bool getPlayerPath(std::string &, std::string &, Unicode::String &, NetworkId &) override { return false; }
    };

    std::string rowText(const UIList &list, int row)
    {
        UIString text;
        list.GetLocalText(row, text);
        return N(text);
    }
    std::string code(const PackedRgb &c) { return Unicode::wideToNarrow(ClientTextManager::getColorCode(c)); }

    // the table entry of `lowerText` as ClientTextManager lists it (colour code + text), empty when absent
    std::string tableEntry(void (*get)(ClientTextManager::UnicodeStringList &), const std::string &text)
    {
        ClientTextManager::UnicodeStringList entries;
        get(entries);
        for (size_t i = 0; i < entries.size(); ++i)
        {
            const std::string e = Unicode::wideToNarrow(entries[i]);
            if (Unicode::wideToNarrow(TextIterator(entries[i]).getPrintableText()) == text)
                return e;
        }
        return std::string();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink([](int, const char *) {});
    PerThreadData::install();
    PerThreadData::threadInstall();

    const std::vector<PackedRgb> palette = { PackedRgb(255, 0, 0), PackedRgb(0, 255, 0), PackedRgb(10, 20, 200), PackedRgb(250, 250, 5) };
    g_files["palette/ui.pal"] = paletteFile(palette);
    PaletteArgb::install();
    PaletteArgbList::install();
    PaletteArgb::FileSource source;
    source.exists = [](const std::string &n) { return g_files.find(n) != g_files.end(); };
    source.open = [](const std::string &n, std::vector<uint8_t> &out) {
        const std::map<std::string, std::vector<uint8_t>>::const_iterator it = g_files.find(n);
        if (it == g_files.end())
            return false;
        out = it->second;
        return true;
    };
    PaletteArgb::setFileSource(source);
    VolumePageHost dialogsHost;
    CuiDialogsHost::setHost(&dialogsHost);
    NoPlayerHost textHost;
    ClientTextManager::setHost(&textHost);
    ClientTextManager::resetForTest();
    ClientTextManager::setColoredWord(W("blaster"), PackedRgb(1, 2, 3));
    ClientTextManager::setColoredSentence(W("hello there"), PackedRgb(4, 5, 6));
    ClientTextManager::setColoredGameText(W("Combat"), PackedRgb(7, 8, 9));

    Loader loader;
    UILoader::UIObjectList tops;
    CHECK(loader.LoadFromString(kDoc, tops) && !tops.empty());
    if (tops.empty())
        return 1;
    UIPage *const top = dynamic_cast<UIPage *>(tops.front());
    top->Attach(nullptr);
    top->Link();
    UIPage *const page = dynamic_cast<UIPage *>(top->GetChild("chatColors"));

    SwgCuiOptChatColors *const pane = new SwgCuiOptChatColors(*page);
    pane->fetch();
    pane->activate();

    // ---- the constructor -------------------------------------------------------------------------------------------------------------------------------------
    CuiColorPicker *const picker = pane->getColorPicker();
    CHECK(picker != nullptr);
    UIVolumePage *const swatches = dynamic_cast<UIVolumePage *>(page->GetObjectFromPath("colorPicker.swatches"));
    CHECK(swatches != nullptr);
    if (!picker || !swatches)
        return 1;
    CHECK(picker->hasPalette());
    CHECK_EQ(picker->getRangeMax(), 4);
    {
        UIString autoSize;
        CHECK(page->GetObjectFromPath("colorPicker")->GetProperty(UILowerString("AutoSizePaletteCells"), autoSize) && N(autoSize) == "true");
        std::vector<UIWidget *> cells;
        dialogsHost.volumePageGetItems(*swatches, cells);
        CHECK_EQ(static_cast<int>(cells.size()), 4);
        if (cells.size() == 4)
            CHECK(cells[2]->GetBackgroundTint() == UIColor(10, 20, 200, 255));
    }
    CHECK_EQ(pane->getListWords()->GetRowCount(), 1);
    CHECK_STR(rowText(*pane->getListWords(), 0).c_str(), (code(PackedRgb(1, 2, 3)) + "blaster").c_str());
    CHECK_EQ(pane->getListSentences()->GetRowCount(), 1);
    CHECK_STR(rowText(*pane->getListSentences(), 0).c_str(), (code(PackedRgb(4, 5, 6)) + "hello there").c_str());
    CHECK_EQ(pane->getListFight()->GetRowCount(), 1);
    CHECK_STR(rowText(*pane->getListFight(), 0).c_str(), (code(PackedRgb(7, 8, 9)) + "Combat").c_str());
    CHECK(!pane->getButtonHighlightRemove()->IsEnabled());

    // a picked swatch colours the selected row (update)
    {
        pane->getListWords()->SelectRow(0);
        pane->OnGenericSelectionChanged(pane->getListWords());
        CHECK(pane->getButtonHighlightRemove()->IsEnabled());
        swatches->SetSelectionIndex(2);
        picker->OnVolumePageSelectionChanged(swatches);
        CHECK_EQ(picker->getCurrentIndex(), 2);
        pane->update(0.0f);
        const std::string expected = code(PackedRgb(10, 20, 200)) + "blaster";
        CHECK_STR(rowText(*pane->getListWords(), 0).c_str(), expected.c_str());
        CHECK_STR(tableEntry(&ClientTextManager::getColoredWords, "blaster").c_str(), expected.c_str());
        CHECK_EQ(pane->getListWords()->GetLastSelectedRow(), 0L);
        // nothing picked since: the next update changes nothing
        ClientTextManager::setColoredWord(W("blaster"), PackedRgb(1, 2, 3));
        pane->update(0.0f);
        CHECK_STR(tableEntry(&ClientTextManager::getColoredWords, "blaster").c_str(), (code(PackedRgb(1, 2, 3)) + "blaster").c_str());
        ClientTextManager::setColoredWord(W("blaster"), PackedRgb(10, 20, 200));
        // the game text list: selecting it clears the other selections and a pick colours its row
        pane->getListFight()->SelectRow(0);
        pane->OnGenericSelectionChanged(pane->getListFight());
        CHECK_EQ(pane->getListWords()->GetLastSelectedRow(), -1L);
        CHECK(!pane->getButtonHighlightRemove()->IsEnabled());
        swatches->SetSelectionIndex(0);
        picker->OnVolumePageSelectionChanged(swatches);
        pane->update(0.0f);
        CHECK_STR(rowText(*pane->getListFight(), 0).c_str(), (code(PackedRgb(255, 0, 0)) + "Combat").c_str());
        CHECK_STR(tableEntry(&ClientTextManager::getColoredGameText, "Combat").c_str(), (code(PackedRgb(255, 0, 0)) + "Combat").c_str());
        pane->getListFight()->SelectRow(-1);
    }

    // the buttons
    {
        swatches->SetSelectionIndex(3);                                                // the picked colour of the buttons: palette entry 3
        UITextbox *const box = pane->getTextHighlight();
        box->SetLocalText(UIString(u"ewok"));
        pane->OnTextboxChanged(box);
        CHECK(pane->getButtonHighlightWord()->IsEnabled() && pane->getButtonHighlightSentence()->IsEnabled());
        pane->OnButtonPressed(pane->getButtonHighlightWord());
        CHECK_EQ(pane->getListWords()->GetRowCount(), 2);
        CHECK_STR(rowText(*pane->getListWords(), 1).c_str(), (code(PackedRgb(250, 250, 5)) + "ewok").c_str());
        CHECK(box->GetLocalText().empty());
        CHECK(!pane->getButtonHighlightWord()->IsEnabled() && !pane->getButtonHighlightSentence()->IsEnabled());
        // a known word: recoloured in place, selected
        box->SetLocalText(UIString(u"blaster"));
        pane->OnButtonPressed(pane->getButtonHighlightWord());
        CHECK_EQ(pane->getListWords()->GetRowCount(), 2);
        CHECK_STR(rowText(*pane->getListWords(), 0).c_str(), (code(PackedRgb(250, 250, 5)) + "blaster").c_str());
        CHECK_EQ(pane->getListWords()->GetLastSelectedRow(), 0L);
        // a known sentence: the table takes the colour, the row is searched in the WORDS list (reads +0xb4): the sentence row keeps its colour
        box->SetLocalText(UIString(u"hello there"));
        pane->OnButtonPressed(pane->getButtonHighlightSentence());
        CHECK_STR(tableEntry(&ClientTextManager::getColoredSentences, "hello there").c_str(), (code(PackedRgb(250, 250, 5)) + "hello there").c_str());
        CHECK_STR(rowText(*pane->getListSentences(), 0).c_str(), (code(PackedRgb(4, 5, 6)) + "hello there").c_str());
        // a new sentence gets a row
        box->SetLocalText(UIString(u"use the force"));
        pane->OnButtonPressed(pane->getButtonHighlightSentence());
        CHECK_EQ(pane->getListSentences()->GetRowCount(), 2);
        // an empty text box does nothing
        pane->OnButtonPressed(pane->getButtonHighlightWord());
        CHECK_EQ(pane->getListWords()->GetRowCount(), 2);

        // Remove: the selected word leaves the list and the table
        pane->getListWords()->SelectRow(1);
        pane->OnButtonPressed(pane->getButtonHighlightRemove());
        CHECK_EQ(pane->getListWords()->GetRowCount(), 1);
        CHECK(tableEntry(&ClientTextManager::getColoredWords, "ewok").empty());
        // with no word selected the selected sentence goes
        pane->getListWords()->SelectRow(-1);
        pane->getListSentences()->SelectRow(1);
        pane->OnButtonPressed(pane->getButtonHighlightRemove());
        CHECK_EQ(pane->getListSentences()->GetRowCount(), 1);
        CHECK(tableEntry(&ClientTextManager::getColoredSentences, "use the force").empty());
        CHECK(!tableEntry(&ClientTextManager::getColoredSentences, "hello there").empty());
    }

    pane->deactivate();                                                                // the picker deactivates, the table is saved (no player: no file)
    CHECK(!picker->isActive());
    pane->release();
    CuiMediator::garbageCollect(true);
    top->Detach(nullptr);
    CuiDialogsHost::setHost(nullptr);
    ClientTextManager::setHost(nullptr);

    std::printf("w18_01_chat_colors_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
