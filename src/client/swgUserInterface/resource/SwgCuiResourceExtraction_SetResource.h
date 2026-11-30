// SwgCuiResourceExtraction_SetResource.h -- the "change resource" page of a harvester ("/res.SetResourcePage", mediator name "WS_ResourceExtraction_SetResource"): the resource pools
// the harvester can mine as a table (icon, name, efficiency); Ok selects the chosen pool for the harvester.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEEXTRACTION_SETRESOURCE_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_SWGCUIRESOURCEEXTRACTION_SETRESOURCE_H

#include "Object.h"   // Watcher<Object> (NetworkId based containers) needs the complete type
#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "UITableModel.h"
#include "Unicode.h"

#include <utility>
#include <vector>

class UIButton;
class UIPage;
class UITable;

class SwgCuiResourceExtraction_SetResource : public CuiMediator, public UIEventCallback
{
public:
    // ---- the table model ---------------------------------------------------------------------------------------------------------------------------
    class TableModel : public UITableModel
    {
    public:
        enum ColumnKind { K_none = 0, K_icon = 1, K_name = 2, K_efficiency = 3 };

        explicit TableModel(SwgCuiResourceExtraction_SetResource &page);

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

        static int getColumnKind(int mode, int col);
        static UITableTypes::CellType getCellTypeOfKind(int kind);                                               // the descriptions

        virtual ~TableModel();

    protected:
        virtual UITableTypes::CellType FindColumnCellType(int col) const;
        virtual int FindColumnCount() const;
        virtual int FindRowCount() const;

    private:
        TableModel(const TableModel &);
        TableModel &operator=(const TableModel &);

        int m_mode;                                                  // +0x48
        SwgCuiResourceExtraction_SetResource *m_page;                // +0x4c
    };

    explicit SwgCuiResourceExtraction_SetResource(UIPage &page);

    virtual bool OnMessage(UIWidget *context, const UIMessage &msg);
    virtual void OnButtonPressed(UIWidget *context);

    void update();
    void clearResources();
    void addResource(const NetworkId &id, const Unicode::String &name, int efficiency);

    NetworkId getResourceAtPosition(int index) const;                                                            // NetworkId::cms_invalid past the end
    int getEfficiencyAtPosition(int index) const;
    Unicode::String getNameAtPosition(int index) const;
    UIWidget *getIconAtPosition(int index) const;
    int getNumResources() const;

    UITable *getTable() const { return m_table; }
    TableModel *getTableModel() const { return m_resourceTableModel; }
    UIButton *getButtonOk() const { return m_buttonOk; }
    UIButton *getButtonCancel() const { return m_buttonCancel; }

protected:
    virtual ~SwgCuiResourceExtraction_SetResource();

    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiResourceExtraction_SetResource(const SwgCuiResourceExtraction_SetResource &);
    SwgCuiResourceExtraction_SetResource &operator=(const SwgCuiResourceExtraction_SetResource &);

    UITable *m_table;                                                // +0x88 "SetResourceTable"
    std::vector<std::pair<NetworkId, float> > *m_hopperContents;     // +0x8c (allocated, never used)
    TableModel *m_resourceTableModel;                                // +0x90
    UIButton *m_buttonOk;                                            // +0x94 "buttonOk"
    UIButton *m_buttonCancel;                                        // +0x98 "buttonCancel"
    std::vector<UIWidget *> m_resourceIcons;                         // +0x9c
    std::vector<NetworkId> m_resources;                              // +0xa8
    std::vector<Unicode::String> m_resourceNames;                    // +0xb4
    std::vector<int> m_efficiencies;                                 // +0xc0
};

#endif
