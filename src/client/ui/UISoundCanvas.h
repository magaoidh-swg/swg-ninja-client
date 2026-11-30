// UISoundCanvas.h -- the audio sink of the UI library (UIManager +8: slot 1 plays a sound file, slot 2 the generic negative sound).
#ifndef SWG_CLIENT_UI_UISOUNDCANVAS_H
#define SWG_CLIENT_UI_UISOUNDCANVAS_H

class UISoundCanvas
{
public:
    virtual ~UISoundCanvas() {}
    virtual void Play(const char *soundFile) = 0;               // slot 1
    virtual void PlaySoundGenericNegative() const {}            // slot 2
};

#endif
