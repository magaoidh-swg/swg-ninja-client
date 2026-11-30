// ClientCellObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTCELLOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTCELLOBJECTTEMPLATE_H

#include "SharedCellObjectTemplate.h"

class ClientCellObjectTemplate : public SharedCellObjectTemplate
{
public:
    explicit ClientCellObjectTemplate(const std::string &filename);
    virtual ~ClientCellObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x360;

private:
    ClientCellObjectTemplate(const ClientCellObjectTemplate &);
    ClientCellObjectTemplate &operator=(const ClientCellObjectTemplate &);
};

#endif
