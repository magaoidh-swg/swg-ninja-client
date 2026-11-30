// ClientShipObjectTemplate.h -- the client object template of ships.  Hand written from on (it was generated with only
// createObject before); no longer writes this file.
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTSHIPOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTSHIPOBJECTTEMPLATE_H

#include "SharedShipObjectTemplate.h"

class ClientInteriorPreloadManager;
class InteriorLayoutReaderWriter;

class ClientShipObjectTemplate : public SharedShipObjectTemplate
{
public:
    explicit ClientShipObjectTemplate(const std::string &filename);
    virtual ~ClientShipObjectTemplate();
    static void install();                                // the original stores the constant 1 in the flag the Shared template accessors read
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();
    static const unsigned originalTemplateSize = 0x478;

    virtual void preloadAssets() const;                   // SharedObjectTemplate::preloadAssets, then the PreloadManager when there is none
    virtual void garbageCollect() const;                  // SharedObjectTemplate::garbageCollect, then the PreloadManager is deleted
    const InteriorLayoutReaderWriter *getInteriorLayout() const;
    void applyInteriorLayout(Object &shipObject) const;

protected:
    virtual void postLoad();

private:
    ClientShipObjectTemplate(const ClientShipObjectTemplate &);
    ClientShipObjectTemplate &operator=(const ClientShipObjectTemplate &);

    InteriorLayoutReaderWriter *m_interiorLayoutReader;          // +0x470
    mutable ClientInteriorPreloadManager *m_preloadManager;      // +0x474
};

#endif
