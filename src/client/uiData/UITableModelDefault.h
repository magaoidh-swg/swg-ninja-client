// UITableModelDefault.h -- the table model backed by a UIDataSourceContainer: one UIDataSource per column (its "Label" / "Type" / "Flags" properties describe the
// column, its UIData children are the cells).
#ifndef SWG_CLIENT_UIDATA_UITABLEMODELDEFAULT_H
#define SWG_CLIENT_UIDATA_UITABLEMODELDEFAULT_H

#include "UITableModel.h"

class UIData;
class UIDataSource;
class UIDataSourceContainer;

class UITableModelDefault : public UITableModel, public UINotification
{
public:
    static const char *const TypeName;   // "TableModelDefault"

    struct PropertyName
    {
        static const UILowerString DataSourceContainer;
    };

    struct DataProperties
    {
        static const UILowerString Value;
        static const UILowerString LocalValue;
        static const UILowerString LocalTooltip;
        static const UILowerString SortValue;
    };

    UITableModelDefault();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);

    void SetDataSourceContainer(UIDataSourceContainer *);
    UIDataSourceContainer *GetDataSourceContainer() const { return mDataContainer; }

    virtual bool GetValueAtText(int row, int col, UIString &value) const;
    virtual bool GetValueAtImage(int row, int col, UIImageStyle *&value) const;
    virtual bool GetValueAtBool(int row, int col, bool &value) const;
    virtual bool GetValueAtWidget(int row, int col, UIWidget *&value) const;
    virtual bool GetValueAtInteger(int row, int col, int &value) const;
    virtual bool GetValueAtFloat(int row, int col, float &value) const;
    virtual bool SetValueAtText(int row, int col, const UIString &value);
    virtual bool SetValueAtImage(int row, int col, const UIImageStyle *value);
    virtual bool SetValueAtBool(int row, int col, bool value);
    virtual bool SetValueAtWidget(int row, int col, const UIWidget *value);
    virtual bool SetValueAtInteger(int row, int col, int value);
    virtual bool SetValueAtFloat(int row, int col, float value);
    virtual bool GetSortKeyAtString(int row, int col, UITableTypes::CellType type, UIString &value) const;
    virtual bool GetSortKeyAtInteger(int row, int col, UITableTypes::CellType type, int &value) const;
    virtual bool GetLocalizedColumnName(int col, UIString &str) const;
    virtual bool GetLocalizedColumnTooltip(int col, UIString &str) const;
    virtual bool GetTooltipAt(int row, int col, UIString &tooltip) const;
    virtual bool SetTooltipAt(int row, int col, const UIString &tooltip);

    bool SetSortKeyAtString(int row, int col, const UIString &value);
    bool SetSortKeyAtInteger(int row, int col, int value);
    UIDataSource *GetColumnDataSource(int col) const;
    UIDataSource *GetColumnDataSource(const char *name) const;
    UIData *GetCellDataLogical(int row, int col) const;
    UIData *GetCellDataVisual(int row, int col, UITableTypes::CellType type = UITableTypes::CT_none) const;
    void ClearData();
    static void ClearData(UIDataSourceContainer &container);
    UIData *AppendCell(int col, const char *name, const UIString &value);
    void ClearTable();

protected:
    virtual ~UITableModelDefault();
    virtual UITableTypes::CellType FindColumnCellType(int col) const;
    virtual int FindColumnCellFlags(int col) const;
    virtual int FindColumnCount() const;
    virtual int FindRowCount() const;

private:
    UITableModelDefault(const UITableModelDefault &);
    UITableModelDefault &operator=(const UITableModelDefault &);

    UIDataSourceContainer *mDataContainer;
};

#endif
