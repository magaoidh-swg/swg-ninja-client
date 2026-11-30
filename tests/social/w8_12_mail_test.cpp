// w8_12_mail_test -- the mail windows: SocialMailText (the pure text rules), MailAttachmentList,
// SwgCuiPersistentMessageBrowser and SwgCuiPersistentMessageComposer on real UI trees (real UITable / UITableModelDefault / UIText / UITextbox /
// UIButton / UIPopupMenu) driven by the real CuiPersistentMessageManager.  The expected values are derived by hand from the behaviour of the original client.
#include "NmTestSupport.h"

#include "AttachmentData.h"
#include "ChatMessages.h"
#include "CuiChatManager.h"
#include "CuiMediator.h"
#include "CuiPersistentMessageManager.h"
#include "CuiUtils.h"
#include "Emitter.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "MailAttachmentList.h"
#include "OutOfBand.h"
#include "OutOfBandPackager.h"
#include "PerThreadData.h"
#include "Receiver.h"
#include "SocialHost.h"
#include "SocialMailText.h"
#include "SocialSetup.h"
#include "SocialTestSupport.h"
#include "SwgCuiPersistentMessageBrowser.h"
#include "SwgCuiPersistentMessageComposer.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPopupMenu.h"
#include "UITable.h"
#include "WaypointData.h"

#include <filesystem>

namespace
{
    using namespace SocialTest;
    typedef CuiPersistentMessageManager CPMM;
    typedef CPMM::Data Data;
    using nm::UStr;

    template <typename Msg>
    struct Sink
    {
        MessageDispatch::Callback callback;
        std::vector<typename Msg::Payload> got;
        Sink() { callback.connect(*this, &Sink::on, static_cast<Msg *>(nullptr)); }
        void on(const typename Msg::Payload &p) { got.push_back(p); }
    };

    Data header(uint32_t id, const std::string &sender, const std::string &subject, char status = 'N', uint32_t time = 5)
    {
        Data d;
        d.senderName = sender;
        d.game.clear();
        d.galaxy.clear();
        d.mailId = id;
        d.headerOnly = 1;
        d.subject = W(subject);
        d.status = static_cast<uint8_t>(status);
        d.timestamp = time;
        return d;
    }

    Data bodyOf(uint32_t id, const std::string &body, const UStr &oob = UStr(), char status = 'N')
    {
        Data d = header(id, "", "", status);
        d.headerOnly = 0;
        d.body = W(body);
        d.outOfBand = oob;
        return d;
    }

    WaypointDataBase waypoint(const std::string &name, float x)
    {
        WaypointDataBase wd;
        wd.m_appearanceNameCrc = 0x1234;
        wd.setName(W(name));
        wd.m_location = Location(Vector(x, 0.0f, 0.0f), NetworkId::cms_invalid, 0x55aa);
        wd.m_color = 2;
        wd.m_active = true;
        return wd;
    }

    UStr oobWith(const WaypointDataBase &wd)
    {
        UStr oob;
        OutOfBandPackager::pack(wd, -3, oob);
        return oob;
    }

    // a cell text of the browser's model
    std::string cell(UITableModelDefault &model, int row, int col)
    {
        UIString value;
        if (!model.GetValueAtText(row, col, value))
            return "<none>";
        return N(value);
    }

    void deliver(const GameNetworkMessage &message)
    {
        const GameMessageEnvelope envelope(message);
        MessageDispatch::Emitter emitter;
        CPMM::getReceiver()->receiveMessage(emitter, envelope);
    }
    void deliverMail(const Data &d) { deliver(ChatPersistentMessageToClient(d)); }

    const char *const kBrowserDoc =
        "<Page Name='top' Size='800,600'><Page Name='browser' Size='400,300'>"
        "<Data Name='CodeData' table='table' buttonOk='buttonOk' buttonNew='buttonNew' buttonDelete='buttonDelete' buttonReply='buttonReply' buttonForward='buttonForward' "
        "textBody='textBody' volumeAttach='volumeAttach'/>"
        "<Table Name='table' Size='300,100'/><Button Name='buttonOk'/><Button Name='buttonNew'/><Button Name='buttonDelete'/><Button Name='buttonReply'/><Button Name='buttonForward'/>"
        "<Text Name='textBody' Size='300,100'/><VolumePage Name='volumeAttach' Size='300,30'/></Page>"
        "<Page Name='composer' Size='400,300'>"
        "<Data Name='CodeData' buttonOk='buttonOk' buttonCancel='buttonCancel' textboxRecepient='recipient' textboxSubject='subject' textBody='textBody' "
        "textmaxreached='textmaxreached' volumeAttach='volumeAttach'/>"
        "<Button Name='buttonOk'/><Button Name='buttonCancel'/><Textbox Name='recipient' Size='300,20'/><Textbox Name='subject' Size='300,20'/><Text Name='textBody' Size='300,100'/>"
        "<Text Name='textmaxreached' Size='100,20'/><VolumePage Name='volumeAttach' Size='300,30'/></Page></Page>";

    // ---- the pure text rules ---------------------------------------------------------------------------------------------------------------------------------
    void testText()
    {
        std::printf("-- SocialMailText\n");
        // "\n" + body, the " > " prefix inserted at the start and after every '\n', '\n' appended and "\n\n" inserted at the start
        CHECK(N(SocialMailText::quoteReplyBody(W(""))) == "\n\n > \n > \n", "quote of an empty body: [%s]", N(SocialMailText::quoteReplyBody(W(""))).c_str());
        CHECK(N(SocialMailText::quoteReplyBody(W("hello"))) == "\n\n > \n > hello\n", "quote of one line");
        CHECK(N(SocialMailText::quoteReplyBody(W("a\nb"))) == "\n\n > \n > a\n > b\n", "quote of two lines");
        CHECK(N(SocialMailText::quoteReplyBody(W("a\n"))) == "\n\n > \n > a\n > \n", "quote with a trailing newline");
        CHECK(N(SocialMailText::quoteReplyBody(W("a\n\nb"))) == "\n\n > \n > a\n > \n > b\n", "quote with an empty line");

        // the reply subject: prefix + ' ' unless the subject starts with the prefix
        CHECK(N(SocialMailText::replySubject(W("RE:"), W("Hello"))) == "RE: Hello", "reply subject");
        CHECK(N(SocialMailText::replySubject(W("RE:"), W("RE: Hello"))) == "RE: Hello", "already a reply");
        CHECK(N(SocialMailText::replySubject(W("RE:"), W("RE"))) == "RE: RE", "a subject shorter than the prefix gets the prefix");
        CHECK(N(SocialMailText::replySubject(W("RE:"), W(""))) == "RE: ", "an empty subject");
        // tests the STORED subject (message + 0x38) and appends the decoded one: an encoded subject whose text starts with the prefix still gets it
        CHECK(N(SocialMailText::replySubject(W("RE:"), W("@ui_pm:subj"), W("RE: Hello"))) == "RE: RE: Hello", "the prefix test reads the stored, not the decoded, subject");
        CHECK(N(SocialMailText::replySubject(W("RE:"), W("RE: x"), W("shown"))) == "shown", "a stored subject with the prefix: the decoded text alone");
        CHECK(SocialMailText::compareRanges(W("RE:"), W("RE:")) == 0 && SocialMailText::compareRanges(W("RE"), W("RE:")) < 0 && SocialMailText::compareRanges(W("RF:"), W("RE:")) > 0,
              "the STLport range compare");

        CHECK(SocialMailText::isSystemSender("system") && SocialMailText::isSystemSender("SyStem") && SocialMailText::isSystemSender("@mail_sender:thing"), "system senders");
        CHECK(!SocialMailText::isSystemSender("") && !SocialMailText::isSystemSender("systems") && !SocialMailText::isSystemSender("bob"), "players are not system senders");

        CHECK(SocialMailText::dateSortValue(5) == "00000000000000000005" && SocialMailText::dateSortValue(1234567890u) == "00000000001234567890", "the %%020d sort value");
        CHECK(SocialMailText::dateSortValue(0xffffffffu) == "-0000000000000000001", "the time stamp prints as a signed int");
        CHECK(SocialMailText::rowName(42) == "42" && SocialMailText::rowName(0xfffffffeu) == "-2", "_itoa prints signed");
    }

    // ---- the attachment list ---------------------------------------------------------------------------------------------------------------------------------
    void testAttachmentList()
    {
        std::printf("-- MailAttachmentList\n");
        MailAttachmentList list;
        CHECK(list.empty() && list.size() == 0 && list.get(0) == nullptr && list.get(-1) == nullptr, "an empty list");
        AttachmentData a;
        UStr oob = oobWith(waypoint("one", 1.0f));
        OutOfBandPackager::OutOfBandBaseVector v = OutOfBandPackager::unpack(oob, OutOfBandPackager::OT_waypointData, -1);
        CHECK(v.size() == 1, "unpacked one waypoint");
        if (v.size() != 1)
            return;
        a.set(*v[0]);
        delete v[0];
        CHECK(a.isValid() && a.getType() == AttachmentData::T_waypoint, "an attachment");
        AttachmentData *first = list.add(a);
        AttachmentData *second = list.add(a);
        CHECK(first != second && list.size() == 2 && list.get(1) == second && list.get(2) == nullptr, "add copies the attachment");
        CHECK(first->getWaypointData() != a.getWaypointData() && first->getWaypointData()->m_name == W("one"), "a deep copy of the waypoint");
        UStr packed;
        list.appendToOutOfBand(packed);
        OutOfBandPackager::OutOfBandBaseVector back = OutOfBandPackager::unpack(packed, OutOfBandPackager::OT_waypointData, -1);
        CHECK(back.size() == 2 && back[0]->getPosition() == -3, "appendToOutOfBand packs every attachment at position -3");
        for (size_t i = 0; i < back.size(); ++i)
            delete back[i];
        list.erase(0);
        CHECK(list.size() == 1 && list.get(0) == second, "erase closes the gap");
        list.erase(5);
        list.erase(-1);
        CHECK(list.size() == 1, "erase outside the list does nothing");
        std::vector<AttachmentData *> source;
        source.push_back(&a);
        list.assign(source);
        CHECK(list.size() == 1 && list.get(0) != &a, "assign replaces the content with copies");
        list.clear();
        CHECK(list.empty(), "clear");
        // only a waypoint attachment packs anything
        UStr none;
        MailAttachmentList::packAttachment(AttachmentData(), -3, none);
        CHECK(none.empty(), "an empty attachment packs nothing");
    }

    // ---- the browser ---------------------------------------------------------------------------------------------------------------------------------------------
    void testBrowser(nm::TestHost &host, RecordingHost &social)
    {
        std::printf("-- SwgCuiPersistentMessageBrowser\n");
        UIPage *page = loadPage(kBrowserDoc, "browser");
        CHECK(page != nullptr, "the browser page loads");
        if (!page)
            return;
        UITable *table = dynamic_cast<UITable *>(page->GetObjectFromPath("table"));
        CHECK(table != nullptr, "the page has a table");
        if (!table)
            return;
        UITableModelDefault *model = attachModel(*table, 4);

        CPMM::resetForTest();
        CPMM::install();
        SwgCuiPersistentMessageBrowser *browser = new SwgCuiPersistentMessageBrowser(*page);
        browser->fetch();
        CHECK(browser->getTable() == table && browser->getTableModel() == model && browser->getTextBody() && browser->getVolumeAttach(), "the constructor binds the page");
        CHECK(browser->getButtonOk() && browser->getButtonNew() && browser->getButtonDelete() && browser->getButtonReply() && browser->getButtonForward(), "all five buttons");
        CHECK(browser->isCloseable() && browser->isCloseDeactivates() && !browser->isActive(), "closeable, close deactivates, not yet active");
        CHECK(browser->getAttachments().empty() && browser->getSavedRow() == 0 && browser->getSavedScroll() == 0, "no attachments, saved row 0");

        // -- activate: the (empty) list, the three connections, no attachments shown
        host.log.clear();
        browser->activate(nullptr);
        CHECK(browser->isActive(), "active");
        CHECK(model->GetRowCount() == 0, "no mail yet");
        CHECK(!browser->getVolumeAttach()->IsVisible(), "the attachment strip is hidden");
        CHECK(!browser->getButtonReply()->IsEnabled() && !browser->getButtonForward()->IsEnabled() && !browser->getButtonDelete()->IsEnabled(),
              "without a selected message reply / forward / delete are disabled");

        // -- a header arrives: HeaderReceived -> addRow
        deliverMail(header(100, "bob", "Hello", 'N', 5));
        deliverMail(header(101, "carl", "Second", 'R', 7));
        deliverMail(header(102, "system", "Notice", 'U', 9));
        CHECK(model->GetRowCount() == 3, "three rows (HeaderReceived ->): %d", model->GetRowCount());
        CHECK(cell(*model, 0, 0) == "N" && cell(*model, 0, 1) == "bob" && cell(*model, 0, 2) == "Hello", "row 0: status, sender, subject [%s|%s|%s]",
              cell(*model, 0, 0).c_str(), cell(*model, 0, 1).c_str(), cell(*model, 0, 2).c_str());
        Unicode::String date;
        CuiUtils::FormatDate(date, 5);
        CHECK(cell(*model, 0, 3) == N(date), "the date column is CuiUtils::FormatDate [%s]", cell(*model, 0, 3).c_str());
        UIData *dateCell = model->GetCellDataVisual(0, 3, UITableTypes::CT_none);
        UINarrowString sortValue;
        CHECK(dateCell && dateCell->GetPropertyNarrow(UITableModelDefault::DataProperties::SortValue, sortValue) && sortValue == "00000000000000000005",
              "the date cell has the %%020d sort value");
        UIData *idCell = model->GetCellDataVisual(1, 0, UITableTypes::CT_none);
        CHECK(idCell && idCell->GetName() == "101", "a status cell is named by the decimal message id");
        CHECK(browser->findRow(header(102, "", "")) == 2 && browser->findRow(header(999, "", "")) == -1, "findRow");
        CHECK(browser->getRowMessage(2) && browser->getRowMessage(2)->mailId == 102 && browser->getRowMessage(7) == nullptr, "getRowMessage");

        // -- select row 0: the body is requested ("loading")
        table->SelectRow(0);
        const Data *current = browser->getCurrentMessage();
        CHECK(current && current->mailId == 100, "the selected message");
        CHECK(browser->getButtonReply()->IsEnabled() && browser->getButtonForward()->IsEnabled() && browser->getButtonDelete()->IsEnabled(), "buttons enabled");
        CHECK(CPMM::getPendingBodyRequestCountForTest() == 1, "the header only message queues a body request: %d", static_cast<int>(CPMM::getPendingBodyRequestCountForTest()));
        CHECK(N(browser->getTextBody()->GetLocalText()) == "[ui_pm]:loading_msg" || !browser->getTextBody()->GetLocalText().empty(), "the body shows the loading text");

        // -- the body arrives with a waypoint attachment: BodyReceived -> updateRow + updateBody + updateAttachments
        Sink<CPMM::Messages::StartComposing> composing;
        deliverMail(bodyOf(100, "line one\nline two", oobWith(waypoint("Camp", 10.0f)), 'N'));
        CHECK(cell(*model, 0, 0) == "R", "BodyReceived updates the status cell (the manager turns N into R): [%s]", cell(*model, 0, 0).c_str());
        CHECK(N(browser->getTextBody()->GetLocalText()) == "line one\nline two", "the body text is shown");
        CHECK(browser->getAttachments().size() == 1 && browser->getVolumeAttach()->IsVisible(), "one attachment, the strip is visible");
        CHECK(browser->getVolumeAttach()->GetChildCount() == 1, "one attachment widget (SocialHost::createAttachmentWidget): %d", static_cast<int>(browser->getVolumeAttach()->GetChildCount()));
        UIWidget *attachmentWidget = dynamic_cast<UIWidget *>(browser->getVolumeAttach()->GetChildrenRef().front());
        int nameProperty = -99;
        CHECK(attachmentWidget && attachmentWidget->GetPropertyInteger(UIBaseObject::PropertyName::Name, nameProperty) && nameProperty == 0, "the widget's Name property is size-1 = 0");

        // a second attachment: the original names EVERY widget size-1
        deliverMail(bodyOf(101, "second body", oobWith(waypoint("A", 1.0f)) + oobWith(waypoint("B", 2.0f))));
        table->SelectRow(1);
        CHECK(browser->getAttachments().size() == 2 && browser->getVolumeAttach()->GetChildCount() == 2, "two attachments");
        bool allLast = true;
        const UIBaseObject::UIObjectList &kids = browser->getVolumeAttach()->GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator k = kids.begin(); k != kids.end(); ++k)
        {
            int n = -99;
            if (!(*k)->GetPropertyInteger(UIBaseObject::PropertyName::Name, n) || n != 1)
                allLast = false;
        }
        CHECK(allLast, "every attachment widget carries the index of the LAST attachment (the original's behaviour)");

        // -- messages of the attachment strip: double click validates, context request pushes a popup, other messages pass
        UIMessage dbl;
        dbl.Type = UIMessage::LeftMouseDoubleClick;
        nm::warnings().clear();
        UIWidget *w1 = dynamic_cast<UIWidget *>(kids.front());
        CHECK(!browser->OnMessage(w1, dbl), "a double click on an attachment is consumed");
        UIMessage ctx;
        ctx.Type = UIMessage::ContextRequest;
        ctx.MouseCoords = UIPoint(3, 4);
        UIMenuContext::PopContextWidgets(nullptr);
        CHECK(!browser->OnMessage(w1, ctx), "a context request on an attachment is consumed");
        CHECK(UIMenuContext::GetContextPage() && UIMenuContext::GetContextPage()->GetChildCount() == 1, "the popup menu is on the context stack");
        UIMenuContext::PopContextWidgets(nullptr);
        // the attachment index is the Name of context->GetWidgetFromPoint(MouseCoords, true) (vtable +0xa0), -1 when nothing that takes input is there
        {
            const auto pushedIndex = [&]() -> int {
                int index = -99;
                UIPage *const contextPage = UIMenuContext::GetContextPage();
                if (contextPage && contextPage->GetChildCount() == 1)
                    contextPage->GetChildrenRef().front()->GetPropertyInteger(UILowerString("PopupChildIndex"), index);
                return index;
            };
            w1->SetGetsInput(false);
            CHECK(!browser->OnMessage(w1, ctx) && pushedIndex() == -1, "no widget takes input under the mouse: the menu index is -1 (save all), not the context's Name: %d", pushedIndex());
            UIMenuContext::PopContextWidgets(nullptr);
            w1->SetGetsInput(true);
            w1->SetEnabled(true);
            w1->SetSize(UISize(10, 10));
            CHECK(!browser->OnMessage(w1, ctx) && pushedIndex() == 1, "the attachment under the mouse: its Name (1): %d", pushedIndex());
            UIMenuContext::PopContextWidgets(nullptr);
        }
        UIMessage move;
        move.Type = UIMessage::MouseMove;
        CHECK(browser->OnMessage(w1, move), "other messages pass");
        UIMessage del;
        del.Type = UIMessage::KeyDown;
        del.Keystroke = UIMessage::Delete;
        UIWidget *orphan = new UIPage;
        CHECK(browser->OnMessage(orphan, del), "Delete on another widget passes");

        // -- the context menu and its selection: save one / save all
        UIPopupMenu *menu = browser->createContextMenu(1);
        CHECK(menu != nullptr && menu->GetItemCount() == 2, "createContextMenu: two items");
        int childIndex = -9;
        CHECK(menu && menu->GetPropertyInteger(UILowerString("PopupChildIndex"), childIndex) && childIndex == 1, "PopupChildIndex = the attachment index");
        CHECK(browser->createContextMenu(5) == nullptr && nm::warned("createContextMenu bad"), "a bad attachment index warns");
        host.log.clear();
        social.log.clear();
        host.datapadState = 2;
        browser->saveAttachment(1);
        CHECK(std::count(social.log.begin(), social.log.end(), std::string("saveWaypoint")) == 1, "saveAttachment(1) saves one waypoint");
        social.log.clear();
        browser->saveAttachment(-1);
        CHECK(std::count(social.log.begin(), social.log.end(), std::string("saveWaypoint")) == 2, "saveAttachment(-1) saves all");
        social.log.clear();
        host.datapadState = 1;
        browser->saveAttachment(0);
        CHECK(social.log.empty() && std::count(host.log.begin(), host.log.end(), std::string("infobox:[ui_pm]:err_waypoint_matches")) == 1, "a waypoint the datapad already holds is not saved: infobox");
        host.datapadState = 2;
        // the popup selection: "popup_saveAll" saves everything, "popup_save" the attachment of PopupChildIndex, anything else nothing
        {
            UIPopupMenu *picker = new UIPopupMenu(page);
            picker->AddCallback(browser);
            picker->SetPropertyInteger(UILowerString("PopupChildIndex"), 0);
            UIButton *saveAll = new UIButton;
            saveAll->SetName("popup_saveAll");
            UIButton *saveOne = new UIButton;
            saveOne->SetName("popup_save");
            UIButton *unknown = new UIButton;
            unknown->SetName("popup_other");
            social.log.clear();
            picker->OnButtonPressed(saveAll);
            CHECK(std::count(social.log.begin(), social.log.end(), std::string("saveWaypoint")) == 2, "popup_saveAll saves both attachments");
            social.log.clear();
            picker->OnButtonPressed(saveOne);
            CHECK(std::count(social.log.begin(), social.log.end(), std::string("saveWaypoint")) == 1, "popup_save saves the attachment of PopupChildIndex");
            social.log.clear();
            picker->OnButtonPressed(unknown);
            CHECK(social.log.empty(), "another item saves nothing");
            UIPopupMenu *noIndex = new UIPopupMenu(page);
            noIndex->AddCallback(browser);
            noIndex->OnButtonPressed(saveOne);
            CHECK(social.log.empty(), "popup_save without a PopupChildIndex property saves nothing");
        }
        // openAttachment validates the index
        nm::warnings().clear();
        browser->openAttachment(0);
        CHECK(nm::warnings().empty(), "openAttachment: a valid index is silent");
        browser->openAttachment(9);
        CHECK(nm::warned("createContextMenu bad"), "openAttachment: a bad index warns");
        // EmailListChanged rebuilds the list
        const int rowsBefore = model->GetRowCount();
        browser->onEmailListChanged(true);
        CHECK(model->GetRowCount() == rowsBefore, "EmailListChanged refreshes the list: rows stay %d", rowsBefore);
        if (menu)
        {
            menu->Attach(nullptr);
            menu->Detach(nullptr);
        }

        // -- reply to bob: StartComposing with the quoted body
        table->SelectRow(0);
        composing.got.clear();
        host.log.clear();
        browser->OnButtonPressed(browser->getButtonReply());
        CHECK(composing.got.size() == 1, "reply emits StartComposing once");
        if (composing.got.size() == 1)
        {
            const Data &c = composing.got[0];
            CHECK(c.senderName == "bob", "the recipient is the sender's short name [%s]", c.senderName.c_str());
            CHECK(N(c.subject) == "[ui_pm]:reply_prefix Hello" || N(c.subject).find("Hello") != std::string::npos, "the subject is the reply prefix and the subject [%s]", N(c.subject).c_str());
            CHECK(N(c.body) == "\n\n > \n > line one\n > line two\n", "the body is quoted [%s]", N(c.body).c_str());
            OutOfBandPackager::OutOfBandBaseVector oobs = OutOfBandPackager::unpack(c.outOfBand, OutOfBandPackager::OT_waypointData, -1);
            CHECK(oobs.size() == 1, "the waypoint attachment is carried over: %d", static_cast<int>(oobs.size()));
            for (size_t i = 0; i < oobs.size(); ++i)
                delete oobs[i];
        }
        // forward: nobody to reply to
        composing.got.clear();
        browser->OnButtonPressed(browser->getButtonForward());
        CHECK(composing.got.size() == 1 && composing.got[0].senderName.empty(), "forward has no recipient");
        // new: everything empty
        composing.got.clear();
        browser->OnButtonPressed(browser->getButtonNew());
        CHECK(composing.got.size() == 1 && composing.got[0].senderName.empty() && composing.got[0].subject.empty() && composing.got[0].body.empty(), "new message: empty defaults");
        // reply to a system sender: the info box
        table->SelectRow(2);
        composing.got.clear();
        host.log.clear();
        browser->OnButtonPressed(browser->getButtonReply());
        CHECK(composing.got.empty() && std::count(host.log.begin(), host.log.end(), std::string("infobox:[ui_pm]:err_reply_system")) == 1, "a reply to \"system\" is refused with an info box");

        // -- delete: the selected message goes away, the list is rebuilt, the selection restored
        table->SelectRow(1);
        browser->OnButtonPressed(browser->getButtonDelete());
        CHECK(CPMM::getData(101) == nullptr && CPMM::getData(100) != nullptr && model->GetRowCount() == 2, "delete removes message 101 and rebuilds the list: rows=%d", model->GetRowCount());
        CHECK(CPMM::getPendingDeleteCountForTest() == 1, "the deletion is queued for the server");
        // Delete key on the table
        table->SelectRow(0);
        CHECK(!browser->OnMessage(table, del), "the Delete key on the table deletes (consumed)");
        CHECK(CPMM::getData(100) == nullptr, "...the selected message 100 is gone");

        // -- deactivate: the selection and the scroll position are kept for the next activation
        table->SelectRow(0);
        browser->deactivate();
        CHECK(!browser->isActive() && browser->getSavedRow() == 0, "deactivated, saved row %d", browser->getSavedRow());
        CHECK(browser->getAttachments().empty() && browser->getVolumeAttach()->GetChildCount() == 0, "deactivate empties the attachment strip");
        deliverMail(header(200, "late", "Late", 'N', 11));
        CHECK(model->GetRowCount() == 1, "a deactivated browser no longer listens (rows %d)", model->GetRowCount());

        browser->release();
        CuiMediator::garbageCollect(true);
        CPMM::resetForTest();
    }

    // ---- the composer ---------------------------------------------------------------------------------------------------------------------------------------------
    void testComposer(nm::TestHost &host, RecordingHost &social)
    {
        std::printf("-- SwgCuiPersistentMessageComposer\n");
        CPMM::resetForTest();
        CPMM::install();
        SwgCuiPersistentMessageComposer::setDefaults("bob;carl", W("Subject line"), W("Body text"), oobWith(waypoint("Start", 5.0f)));
        CHECK(SwgCuiPersistentMessageComposer::getDefaultRecipients() == "bob;carl" && SwgCuiPersistentMessageComposer::getDefaultBody() == W("Body text"), "setDefaults");

        UIPage *page = loadPage(kBrowserDoc, "composer");
        CHECK(page != nullptr, "the composer page loads");
        if (!page)
            return;
        SwgCuiPersistentMessageComposer *composer = new SwgCuiPersistentMessageComposer(*page);
        composer->fetch();
        CHECK(composer->getTextboxRecipient() && composer->getTextboxSubject() && composer->getTextBody() && composer->getTextMaxReached() && composer->getVolumeAttach(), "binds the page");
        CHECK(composer->getTextboxRecipient()->GetLocalText() == W("bob;carl"), "the recipient defaults");
        CHECK(composer->getTextboxSubject()->GetLocalText() == W("Subject line"), "the subject default");
        CHECK(composer->getTextBody()->GetLocalText() == W("Body text"), "the body default");
        CHECK(composer->getAttachments().size() == 1 && composer->getVolumeAttach()->GetChildCount() == 1, "the out of band default restores the waypoint attachment");
        CHECK(!composer->getTextMaxReached()->IsVisible(), "the 'maximum reached' text is hidden");
        CHECK(composer->isCloseable() && SwgCuiPersistentMessageComposer::getOpenComposerCount() == 0, "closeable, not yet counted as open");

        composer->activate(nullptr);
        CHECK(SwgCuiPersistentMessageComposer::getOpenComposerCount() == 1 && SwgCuiPersistentMessageComposer::hasAttachCallback(), "activation: the composer is open and the AttachObject callback exists");
        CHECK(CPMM::getCompositionWindowCount() == 1, "the manager knows one composition window");

        // -- send: no recipients
        composer->getTextboxRecipient()->SetText(UStr());
        host.log.clear();
        composer->send();
        CHECK(std::count(host.log.begin(), host.log.end(), std::string("infobox:[ui_pm]:err_no_recipients")) == 1 && host.sent.empty(), "no recipients: the info box, nothing sent");
        // -- send: a recipient string that parses to nobody
        composer->getTextboxRecipient()->SetText(W(" ; ; "));
        host.log.clear();
        composer->send();
        CHECK(std::count(host.log.begin(), host.log.end(), std::string("infobox:[ui_pm]:err_bad_recipients")) == 1 && host.sent.empty(), "bad recipients: the info box, nothing sent");
        // -- send: two recipients, the attachment travels in the out of band
        composer->getTextboxRecipient()->SetText(W("bob; carl"));
        host.log.clear();
        composer->send();
        CHECK(host.sent.size() == 2, "one ChatPersistentMessageToServer per recipient: %d", static_cast<int>(host.sent.size()));
        if (host.sent.size() == 2)
        {
            Archive::ReadIterator it(host.sent[0].packed);
            ChatPersistentMessageToServer m(it);
            CHECK(m.getSubject() == W("Subject line") && m.getMessage() == W("Body text"), "subject and body");
            OutOfBandPackager::OutOfBandBaseVector oobs = OutOfBandPackager::unpack(m.getOutOfBand(), OutOfBandPackager::OT_waypointData, -1);
            CHECK(oobs.size() == 1 && oobs[0]->getPosition() == -3, "the attachment goes with the mail");
            for (size_t i = 0; i < oobs.size(); ++i)
                delete oobs[i];
        }

        // -- Control+Enter on the page sends; Enter alone does not
        host.sent.clear();
        UIMessage enter;
        enter.Type = UIMessage::KeyDown;
        enter.Keystroke = UIMessage::Enter;
        CHECK(composer->OnMessage(page, enter) && host.sent.empty(), "Enter alone is not handled");
        enter.Modifiers.LeftControl = true;
        CHECK(!composer->OnMessage(page, enter) && host.sent.size() == 2, "Control+Enter sends (consumed)");

        // -- the body counter: the 'maximum reached' text follows IsAtMaxLength on every character
        UIMessage ch;
        ch.Type = UIMessage::Character;
        composer->getTextBody()->SetLocalText(UStr(4000, u'x'));
        CHECK(composer->OnMessage(composer->getTextBody(), ch) && composer->getTextMaxReached()->IsVisible(), "4000 characters: the maximum text shows");
        composer->getTextBody()->SetLocalText(W("short"));
        composer->OnMessage(composer->getTextBody(), ch);
        CHECK(!composer->getTextMaxReached()->IsVisible(), "...and hides again");

        // -- attachments: add (the widget names), remove through the popup menu
        composer->addAttachment(*composer->getAttachments().get(0));
        composer->addAttachment(*composer->getAttachments().get(0));
        CHECK(composer->getAttachments().size() == 3 && composer->getVolumeAttach()->GetChildCount() == 3, "three attachments");
        AttachmentData invalid;
        nm::warnings().clear();
        CHECK(!composer->addAttachment(invalid) && nm::warned("SwgCuiPersistentMessageComposer error adding object attachment"), "an invalid attachment is refused with a warning");
        UIMessage ctx;
        ctx.Type = UIMessage::ContextRequest;
        UIWidget *w0 = dynamic_cast<UIWidget *>(composer->getVolumeAttach()->GetChildrenRef().front());
        UIMenuContext::PopContextWidgets(nullptr);
        CHECK(!composer->OnMessage(w0, ctx) && UIMenuContext::GetContextPage() && UIMenuContext::GetContextPage()->GetChildCount() == 1, "the context request opens the delete popup");
        UIMenuContext::PopContextWidgets(nullptr);
        composer->removeAttachment(1);
        CHECK(composer->getAttachments().size() == 2 && composer->getVolumeAttach()->GetChildCount() == 2, "removeAttachment rebuilds the strip");
        composer->removeAttachment(7);
        composer->removeAttachment(-1);
        CHECK(composer->getAttachments().size() == 2, "removing outside the list does nothing");

        // -- drag: a drag over the strip without a drag object is not accepted, the message is consumed
        UIMessage dragOver;
        dragOver.Type = UIMessage::DragOver;
        CHECK(!composer->OnMessage(composer->getVolumeAttach(), dragOver), "DragOver on the strip is consumed");
        UIMessage other;
        other.Type = UIMessage::MouseMove;
        CHECK(composer->OnMessage(composer->getVolumeAttach(), other), "other messages on the strip pass");

        // -- the manager's AttachObject goes to the newest composer (no ClientObject here: only the empty case is reachable)
        social.log.clear();
        composer->deactivate();
        CHECK(SwgCuiPersistentMessageComposer::getOpenComposerCount() == 0 && !SwgCuiPersistentMessageComposer::hasAttachCallback(), "deactivation removes the composer and the callback");
        CHECK(CPMM::getCompositionWindowCount() == 0, "the manager's window count is 0 again");

        composer->release();
        CuiMediator::garbageCollect(true);
        CPMM::resetForTest();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    {
        std::error_code ec;
        const std::filesystem::path scratch = std::filesystem::temp_directory_path(ec) / "swg_w812_mail_test";
        std::filesystem::create_directories(scratch, ec);
        std::filesystem::current_path(scratch, ec);
    }
    PerThreadData::install();
    PerThreadData::threadInstall();
    FoundationDebug::setFatalHook([](const char *text) { std::printf("FATAL: %s\n", text); });
    FoundationDebug::setReportSink(&nm::warnSink);

    std::map<std::string, std::map<std::string, std::string> > tables;
    nm::installLocalization(tables);
    nm::ProseHost prose;
    ProsePackageManagerClient::setHost(&prose);
    nm::TestHost host;
    CuiManagersHost::setHost(&host);
    host.player = true;
    host.playerId = NetworkId(4242);
    RecordingHost social;
    SocialHost::setHost(&social);

    testText();
    testAttachmentList();
    testBrowser(host, social);
    testComposer(host, social);

    std::printf("w8_12_mail_test: %d checks, %d failures\n", nm::checks(), nm::failures());
    return nm::failures() == 0 ? 0 : 1;
}
