// CuiHueObject.h -- the older "hue" picker: the colour swatches are children of the volume page "volume1.volume" of the page "script.hueobject"; picking one sets the palette
// index of a customization variable of an object (and of the related objects).
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUIHUEOBJECT_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUIHUEOBJECT_H

#include "CuiMediator.h"
#include "NetworkId.h"

#include <map>
#include <string>
#include <vector>

class UIButton;
class UIDataSourceContainer;
class UIPage;

class CuiHueObject : public CuiMediator, public UIEventCallback
{
public:
    explicit CuiHueObject(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);

    void setTarget(const NetworkId &object, int a, int b);
    void setRelated(const std::vector<NetworkId> &related);
    void setColumns(int columns) { m_columns = columns; }
    void setAutoColumns(bool on) { m_autoColumns = on; m_columns = 0; }

    int getCurrentIndex();
    void selectIndex(int index);
    void revert();
    void layoutSwatches();

    // the "columns" property of every child of a data source container, by child name
    static void buildColumnsTable(const UIDataSourceContainer &container);
    static const std::map<std::string, int> &getColumnsTable();

    // a copy of the page "/script.hueobject" of `root` is added on top of the root and linked, and a picker is made on it; null when the page does not exist
    static CuiHueObject *create(UIPage &root);

    int getOriginalIndex() const { return m_originalIndex; }
    int getCount() const { return m_count; }
    bool getAutoSize() const { return m_autoSize; }
    const NetworkId &getTarget() const { return m_target; }
    const std::string &getVariableName() const { return m_variable; }
    UIWidget *getVolumePage() const { return m_volumePage; }
    UIButton *getButtonRevert() const { return m_revert; }
    int getTargetParameterA() const { return m_a; }
    int getTargetParameterB() const { return m_b; }

protected:
    virtual ~CuiHueObject();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiHueObject();
    CuiHueObject(const CuiHueObject &);
    CuiHueObject &operator=(const CuiHueObject &);

    void applyColor(const NetworkId &object, int index, unsigned flags);

    UIWidget *m_volumePage;       // +0x88  "volume1.volume"
    UIButton *m_cancel;           // +0x8c  "btnCancel"
    UIButton *m_revert;           // +0x90  "btnRevert"
    int m_originalIndex;          // +0x94
    int m_count;                  // +0x98
    NetworkId m_target;           // +0xa0
    std::string m_variable;       // +0xa4
    std::vector<NetworkId> m_related;   // +0xb0
    bool m_autoSize;              // +0xb4
    int m_columns;                // +0xb8
    bool m_autoColumns;           // +0xbc
    int m_a, m_b;                 // +0xc0 / +0xc4
};

#endif
