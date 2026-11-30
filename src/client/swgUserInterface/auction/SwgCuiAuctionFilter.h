// SwgCuiAuctionFilter.h -- the filter panel of a bazaar / vendor list: the item type tree, the location radio buttons (galaxy / planet / city / market), the text, minimum and
// maximum price boxes and the "include entrance fee" check box.  It tells its list pane to query again (Messages::Changed) one frame after the user changes something.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONFILTER_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONFILTER_H

#include "CuiMediator.h"
#include "Transceiver.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <string>
#include <vector>

class SwgCuiAuctionTypeTree;
class UICheckbox;
class UITextbox;
namespace MessageDispatch { class Callback; }

class SwgCuiAuctionFilter : public CuiMediator, public UIEventCallback
{
public:
    struct Messages
    {
        struct Changed { typedef SwgCuiAuctionFilter Payload; };
    };
    struct Transceivers
    {
        typedef MessageDispatch::Transceiver<const Messages::Changed::Payload &, Messages::Changed> Changed;
    };

    typedef std::vector<int> ObjectTypeVector;

    SwgCuiAuctionFilter(UIPage &page, const char *debugName, bool includeAllNode);

    virtual void OnCheckboxSet(UIWidget *context);                    // UIEventCallback slot 12
    virtual void OnGenericSelectionChanged(UIWidget *context);        // UIEventCallback slot 27
    virtual void update(float deltaTimeSecs);

    void onItemTypeListChanged(const std::string &version);           // updateFilterTree

    int getSelectedLocation() const;                                  // 0 galaxy, 1 planet, 2 city, 3 market
    const Unicode::String &getTextFilterAll() const;
    const Unicode::String &getTextFilterAny() const;
    int getPriceFilterMin() const;
    int getPriceFilterMax() const;
    bool getPriceFilterIncludesEntranceFee() const;
    ObjectTypeVector getSelectedObjectType(int &selectedObjectTemplateId) const;
    int getSelectedObjectType() const;
    void setSelectedObjectType(int type, bool requestRefresh);

    Transceivers::Changed &getTransceiverChanged() { return *m_transceiverChanged; }

    // the object types the type tree leaves out (the static vector the constructor fills and sorts once; read by the tree builder)
    static const std::vector<int> &getExcludedObjectTypes();

    // test access
    bool getRequestUpdateNextFrame() const { return m_requestUpdateNextFrame; }
    bool getIgnoreFilterChange() const { return m_ignoreFilterChange; }
    const std::string &getItemTypeListVersion() const { return m_itemTypeListVersion; }
    UICheckbox *getRadio(int location) const { return location == 0 ? m_radioGalaxy : location == 1 ? m_radioPlanet : location == 2 ? m_radioCity : m_radioMarket; }
    UITextbox *getTextboxTextFilter() const { return m_textboxTextFilter; }
    UITextbox *getTextboxMinPriceFilter() const { return m_textboxMinPriceFilter; }
    UITextbox *getTextboxMaxPriceFilter() const { return m_textboxMaxPriceFilter; }
    UICheckbox *getIncludeEntranceFee() const { return m_includeEntranceFee; }
    SwgCuiAuctionTypeTree *getTypeTree() const { return m_tree; }

protected:
    virtual ~SwgCuiAuctionFilter();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiAuctionFilter(const SwgCuiAuctionFilter &);
    SwgCuiAuctionFilter &operator=(const SwgCuiAuctionFilter &);

    void requestUpdate();
    void updateFilterTree();

    MessageDispatch::Callback *m_callback;                            // +0x88
    SwgCuiAuctionTypeTree *m_tree;                                    // +0x8c (the "treeTypes" widget behind the host's adapter)
    UICheckbox *m_radioGalaxy;                                        // +0x90
    UICheckbox *m_radioPlanet;                                        // +0x94
    UICheckbox *m_radioCity;                                          // +0x98
    UICheckbox *m_radioMarket;                                        // +0x9c
    UITextbox *m_textboxTextFilter;                                   // +0xa0
    UITextbox *m_textboxMinPriceFilter;                               // +0xa4
    UITextbox *m_textboxMaxPriceFilter;                               // +0xa8
    UICheckbox *m_includeEntranceFee;                                 // +0xac
    Transceivers::Changed *m_transceiverChanged;                      // +0xb0
    bool m_requestUpdateNextFrame;                                    // +0xb4
    bool m_ignoreFilterChange;                                        // +0xb5
    std::string m_itemTypeListVersion;                                // +0xb8
    bool m_includeAllNode;                                            // +0xc4
    const void *m_currentlySelectedRowDSC;                            // +0xc8
};

#endif
