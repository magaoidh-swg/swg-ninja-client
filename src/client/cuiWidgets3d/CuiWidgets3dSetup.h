// CuiWidgets3dSetup.h -- registers the loader tags of the CUI 3D object widgets with the UI loader.
#ifndef SWG_CLIENT_CUIWIDGETS3D_CUIWIDGETS3DSETUP_H
#define SWG_CLIENT_CUIWIDGETS3D_CUIWIDGETS3DSETUP_H

namespace CuiWidgets3dSetup
{
    void install();

    // the four tags of this library in the order (ObjectViewer, Paperdoll, ObjectListViewer, GenericRenderer)
    enum { TagCount = 4 };
    const char *getTagName(int index);

    // true when `tag` is already in the UILoaderSetup registry
    bool isRegistered(const char *tag);
}

#endif
