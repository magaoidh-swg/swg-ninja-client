// ApplicationVersion.h -- version marker blob embedded in the executable.
#ifndef SWG_FOUNDATION_APPLICATIONVERSION_H
#define SWG_FOUNDATION_APPLICATIONVERSION_H

class ApplicationVersion
{
public:
    static bool isBootlegBuild();
    static bool isPublishBuild();
    static const char *getPublicVersion();
    static const char *getInternalVersion();

    // test seam: replaces the marker blob (must be at least "ApplicationVersionMarker 000 " long); nullptr restores the real one
    static void setMarkerForTesting(const char *marker);
    static bool isBranded();
};

#endif
