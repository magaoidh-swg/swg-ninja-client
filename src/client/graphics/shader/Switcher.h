// Switcher.h -- sharedSwitcher: the state generators behind SwitchShader / SwitchTextureShader (and, elsewhere in the client, switch appearances).
//
#ifndef SWG_CLIENT_GRAPHICS_SHADER_SWITCHER_H
#define SWG_CLIENT_GRAPHICS_SHADER_SWITCHER_H

class Iff;

class Switcher
{
public:
    virtual ~Switcher();
    virtual bool needsAlter() const = 0;
    virtual void alter(float time) = 0;
    virtual int  getState() const = 0;
    virtual int  getNumberOfStates() const = 0;
protected:
    Switcher();
private:
    Switcher(const Switcher &);
    Switcher &operator=(const Switcher &);
};

class SwitcherTemplate
{
public:
    static SwitcherTemplate *create(Iff &iff);            // the dispatch (SwitcherTemplate::create)
    virtual ~SwitcherTemplate();
    virtual Switcher *create() const = 0;
protected:
    SwitcherTemplate();
private:
    SwitcherTemplate(const SwitcherTemplate &);
    SwitcherTemplate &operator=(const SwitcherTemplate &);
};

#endif
