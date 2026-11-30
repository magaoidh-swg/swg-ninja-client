// CuiColorPicker.h -- picks a palette index for a customization variable of an object (or a plain palette): a volume page of colour swatches, a sample, revert / cancel.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUICOLORPICKER_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUICOLORPICKER_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "Object.h"
#include "Unicode.h"

#include <memory>
#include <string>
#include <vector>

class CuiPaletteVariable;
class UIButton;
class UIPage;
class UIText;

class CuiColorPicker : public CuiMediator, public UIEventCallback
{
public:
    explicit CuiColorPicker(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);
    virtual void update(float deltaTimeSecs);
    virtual void handleMediatorPropertiesChanged();

    typedef std::vector<UIColor> Palette;

    // picks `variable` of `object`: the palette and the original index come from the variable, the range is clipped to [rangeMin, rangeMax]
    void setTarget(const NetworkId &object, const std::string &variable, int rangeMin, int rangeMax);
    // picks from a plain palette (mode 1)
    void setPalette(const std::shared_ptr<const Palette> &palette);
    // the objects that follow the colour that is picked (applied with the shared flag only)
    void setRelated(const std::vector<NetworkId> &related, bool select);
    void setRelatedObjects(const std::vector<Watcher<Object> > &related, bool select);
    void setText(const Unicode::String &text);
    void setColumns(int columns) { m_columns = columns; }
    void setAutoColumns(bool on) { m_autoColumns = on; m_columns = 0; }

    int getCurrentIndex();
    void selectIndex(int index);
    void revert();
    void layoutSwatches();
    void layoutGrid();
    void publishProperties();

    // the variable of an object by name: the plain name, then (flags & 1) "/shared_owner/" + name, then (flags & 2) "/private/" + name
    static CuiPaletteVariable *findVariable(const NetworkId &object, const std::string &name, unsigned flags);
    static CuiPaletteVariable *findVariable(const Object &object, const std::string &name, unsigned flags);

    // additive: the pieces SwgCuiAvatarCustomizationBase needs of the picker -- the objects the picker follows (the vector at +0xbc) (stores the
    // highest palette index into +0xa0, the range maximum) and the read-and-clear of the "user changed" flag at +0xce
    const std::vector<NetworkId> &getRelated() const { return m_related; }
    void setMaximumPaletteIndex(int maxIndex) { m_rangeMax = maxIndex; }
    bool checkAndResetUserChanged() { const bool b = m_modified; m_modified = false; return b; }
    bool hasPalette() const { return static_cast<bool>(m_palette); }
    const std::string &getPaletteName() const { return m_paletteName; }

    int getOriginalIndex() const { return m_originalIndex; }
    int getRangeMin() const { return m_rangeMin; }
    int getRangeMax() const { return m_rangeMax; }
    int getMode() const { return m_mode; }
    bool wasChanged() const { return m_changed; }
    bool wasModified() const { return m_modified; }
    const std::string &getVariableName() const { return m_variable; }
    UIWidget *getVolumePage() const { return m_volumePage; }
    UIButton *getButtonRevert() const { return m_revert; }
    UIPage *getSamplePage() const { return m_sample; }

protected:
    virtual ~CuiColorPicker();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiColorPicker();
    CuiColorPicker(const CuiColorPicker &);
    CuiColorPicker &operator=(const CuiColorPicker &);

    void applyColor(const NetworkId &object, int index, unsigned flags);
    void applyColor(const Object &object, int index, unsigned flags);

    UIWidget *m_volumePage;                        // +0x88  "volumePage" (a UIVolumePage)
    UIButton *m_cancel;                            // +0x8c  "buttonCancel"
    UIButton *m_revert;                            // +0x90  "buttonRevert"
    UIPage *m_sample;                              // +0x94  "pageSample"
    int m_originalIndex;                           // +0x98
    int m_rangeMin;                                // +0x9c
    int m_rangeMax;                                // +0xa0
    std::shared_ptr<const Palette> m_palette;      // +0xa4
    std::string m_paletteName;                    // reconstruction adapter preserves the original PaletteArgb identity
    NetworkId m_target;                            // +0xa8
    std::string m_variable;                        // +0xac
    UIWidget *m_sampleElement;                     // +0xb8  "sampleElement"
    std::vector<NetworkId> m_related;              // +0xbc
    std::vector<Watcher<Object> > m_relatedObjects; // watched, including objects without network IDs
    bool m_autoSize;                               // +0xc0
    UIText *m_text;                                // +0xc4  "text" (optional)
    int m_columns;                                 // +0xc8
    bool m_autoColumns;                            // +0xcc
    bool m_changed;                                // +0xcd
    bool m_modified;                               // +0xce
    int m_lastWidth, m_lastHeight;                 // +0xd0 / +0xd4
    int m_mode;                                    // +0xd8
};

#endif
