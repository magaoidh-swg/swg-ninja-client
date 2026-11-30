// SwgCuiResourceExtraction_Hopper.h -- the hopper page of a harvester ("/res.HopperPage", mediator name "WS_ResourceExtraction_Hopper"): the resources in the hopper as a table (icon,
// name, amount) with the buttons to retrieve or discard a quantity of the selected row, to dump the whole hopper, and Ok.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEEXTRACTION_HOPPER_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEEXTRACTION_HOPPER_H

#include "Object.h"   // Watcher<Object> (NetworkId based containers) needs the complete type
#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "UITableModel.h"

#include <utility>
#include <vector>

namespace MessageDispatch { class Callback; }

class CuiMessageBox;
class SwgCuiResourceExtraction_Quantity;
class UIButton;
class UIPage;
class UIText;
class UITable;

class SwgCuiResourceExtraction_Hopper : public CuiMediator, public UIEventCallback
{
public:
    typedef std::pair<NetworkId, float> HopperContentElement;
    typedef std::vector<HopperContentElement> HopperContentsVector;

    // ---- the table model ---------------------------------------------------------------------------------------------------------------------------
    class TableModel : public UITableModel
    {
    public:
        enum ColumnKind { K_none = 0, K_icon = 1, K_name = 2, K_amount = 3 };

        explicit TableModel(SwgCuiResourceExtraction_Hopper &hopper);

        virtual bool GetValueAtText(int row, int col, UIString &value) const;
        virtual bool GetValueAtBool(int row, int col, bool &value) const;
        virtual bool GetValueAtWidget(int row, int col, UIWidget *&value) const;
        virtual bool GetValueAtInteger(int row, int col, int &value) const;
        virtual bool GetSortKeyAtInteger(int row, int col, UITableTypes::CellType type, int &value) const;
        virtual bool GetLocalizedColumnName(int col, UIString &str) const;
        virtual bool GetLocalizedColumnTooltip(int col, UIString &str) const;
        virtual UIWidget *GetDragWidgetAt(int row, int col);
        virtual UIBaseObject *Clone() const;

        void setMode(int mode);
        int getMode() const { return m_mode; }
        void updateTableColumnSizes(UITable &table);

        // the column kind of column `col` (0 when the mode is not 0)
        static int getColumnKind(int mode, int col);
        // the static column descriptions: the cell type of a kind (0 none, 4 widget, 1 text, 5 integer)
        static UITableTypes::CellType getCellTypeOfKind(int kind);

        virtual ~TableModel();

    protected:
        virtual UITableTypes::CellType FindColumnCellType(int col) const;
        virtual int FindColumnCount() const;
        virtual int FindRowCount() const;

    private:
        TableModel(const TableModel &);
        TableModel &operator=(const TableModel &);

        int m_mode;                                                  // +0x48
        SwgCuiResourceExtraction_Hopper *m_hopper;                   // +0x4c
    };

    explicit SwgCuiResourceExtraction_Hopper(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);

    void update();
    void clearResources();

    NetworkId getResourceAtPosition(int index) const;                                                            // NetworkId::cms_invalid past the end
    UIPage *getResourceHopperAtPosition(int index) const;
    UIWidget *getResourceIconAtPosition(int index) const;
    int getNumResources() const;
    float getHopperSizeForResource(const NetworkId &resource) const;

    // the two texts and the bar width of a per-resource page (the page is always null in this build, which makes the call a no-op)
    void updateHopperContentBarPage(const std::pair<NetworkId, unsigned short> &elem, float contentsCur, int maxContents, UIWidget *page) const;

    // the EmptyCompleted message handler (update and ask the server for the pool data again)
    void onEmptyCompleted(const bool &payload);
    // the callback of the "dump all" yes / no box
    static void onDumpAllBoxCompleted(const CuiMessageBox &box);

    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonDiscard() const { return m_buttonDiscard; }
    UIButton *getButtonRetrieve() const { return m_buttonRetrieve; }
    UIButton *getButtonDumpAll() const { return m_buttonDumpAll; }
    UIText *getTextDisplay() const { return m_textDisplay; }
    UITable *getHopperTable() const { return m_hopperTable; }
    TableModel *getTableModel() const { return m_resourceTableModel; }
    SwgCuiResourceExtraction_Quantity *getQuantityMediator() const { return m_mediatorQuantity; }
    const HopperContentsVector &getHopperContents() const { return *m_hopperContents; }

protected:
    virtual ~SwgCuiResourceExtraction_Hopper();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiResourceExtraction_Hopper(const SwgCuiResourceExtraction_Hopper &);
    SwgCuiResourceExtraction_Hopper &operator=(const SwgCuiResourceExtraction_Hopper &);

    UIButton *m_buttonOk;                                            // +0x88 "buttonOk"
    UIButton *m_buttonDiscard;                                       // +0x8c "buttonDump"
    UIButton *m_buttonRetrieve;                                      // +0x90 "buttonRetrieve"
    UIButton *m_buttonDumpAll;                                       // +0x94 "buttonDumpAll"
    UIText *m_textDisplay;                                           // +0x98 "textDisplay"
    UITable *m_hopperTable;                                          // +0x9c "hopperTable"
    SwgCuiResourceExtraction_Quantity *m_mediatorQuantity;           // +0xa0
    UIWidget *m_sampleResource;                                      // +0xa4 (never assigned)
    HopperContentsVector *m_hopperContents;                          // +0xa8
    TableModel *m_resourceTableModel;                                // +0xac
    std::vector<UIWidget *> m_resourceIcons;            // +0xb0
    std::vector<NetworkId> m_resources;                              // +0xbc
    std::vector<UIPage *> m_resourceHoppers;                         // +0xc8
    MessageDispatch::Callback *m_callback;                           // +0xd4
};

#endif
