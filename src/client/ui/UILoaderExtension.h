// UILoaderExtension.h / UIStandardLoader.h -- object factories registered with the UILoader under a tag name.
#ifndef SWG_CLIENT_UI_UILOADEREXTENSION_H
#define SWG_CLIENT_UI_UILOADEREXTENSION_H

class UIBaseObject;

class UILoaderExtension
{
public:
    virtual UIBaseObject *Create() const = 0;
    virtual ~UILoaderExtension() {}
};

// Standard Object Instanciator Template
template <class T> class UIStandardLoader : public UILoaderExtension
{
public:
    UIBaseObject *Create() const { return new T; }
    const char *GetTypeName() const { return T::TypeName; }
};

#endif
