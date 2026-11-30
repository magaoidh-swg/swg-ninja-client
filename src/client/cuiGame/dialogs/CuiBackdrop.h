// CuiBackdrop.h -- the 3D scene behind a screen (the character creation / selection rooms) and the backdrop images the screen can switch between.
#ifndef SWG_CLIENT_CUIGAME_DIALOGS_CUIBACKDROP_H
#define SWG_CLIENT_CUIGAME_DIALOGS_CUIBACKDROP_H

#include "CuiMediator.h"
#include "UINotification.h"
#include "UIWidget.h"

class UIPage;

// The scene SceneRenderer drives each frame (the three engine calls of the original scene object) and the object whose lifetime it shares
// (the object at +0x108, deleted through its virtual destructor).
class CuiBackdropScene
{
public:
    virtual ~CuiBackdropScene() {}
    virtual void begin() = 0;
    virtual void alter(float deltaTimeSecs) = 0;
    virtual void render() = 0;
};

class CuiBackdropOwner
{
public:
    virtual ~CuiBackdropOwner() {}
};

class CuiBackdrop : public CuiMediator
{
public:
    class SceneRenderer : public UIWidget, public UINotification
    {
    public:
        SceneRenderer();                                              // listens to the UIClock

        virtual const char *GetTypeName() const;
        virtual UIBaseObject *Clone() const;
        virtual UIStyle *GetStyle() const;                            // none
        virtual void Render(UICanvas &) const;                        // nothing: the scene is drawn from Notify
        virtual void Notify(UINotificationServer *, UIBaseObject *, UINotification::Code);

        // deletes the old owner and scene, takes the new ones
        void setScene(CuiBackdropOwner *owner, CuiBackdropScene *scene);
        CuiBackdropOwner *getOwner() const { return m_owner; }
        CuiBackdropScene *getScene() const { return m_scene; }

    protected:
        virtual ~SceneRenderer();

    private:
        SceneRenderer(const SceneRenderer &);
        SceneRenderer &operator=(const SceneRenderer &);

        CuiBackdropOwner *m_owner;       // +0x108
        CuiBackdropScene *m_scene;       // +0x10c
    };

    explicit CuiBackdrop(UIPage &page);

    void setScene(CuiBackdropOwner *owner, CuiBackdropScene *scene);
    SceneRenderer *getRenderer() const { return m_renderer; }
    int getBackdropCount() const { return m_count; }
    UIWidget *getBackdrop(int index) const { return index >= 0 && index < m_count && m_backdrops ? m_backdrops[index] : nullptr; }

    // shows the backdrop image `index` and hides the others
    void select(int index);
    // the same on the process-wide backdrop, nothing without one
    static void selectBackdrop(int index);
    static CuiBackdrop *getInstance();

protected:
    virtual ~CuiBackdrop();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    CuiBackdrop();
    CuiBackdrop(const CuiBackdrop &);
    CuiBackdrop &operator=(const CuiBackdrop &);

    SceneRenderer *m_renderer;       // +0x84
    int m_count;                     // +0x88
    UIWidget **m_backdrops;          // +0x8c

    static CuiBackdrop *ms_instance;
};

#endif
