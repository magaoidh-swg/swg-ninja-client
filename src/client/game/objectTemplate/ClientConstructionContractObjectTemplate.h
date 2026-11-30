// ClientConstructionContractObjectTemplate.h -- generated code (createObject only).
//
#ifndef SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTCONSTRUCTIONCONTRACTOBJECTTEMPLATE_H
#define SWG_CLIENT_GAME_OBJECTTEMPLATE_CLIENTCONSTRUCTIONCONTRACTOBJECTTEMPLATE_H

#include "SharedConstructionContractObjectTemplate.h"

class ClientConstructionContractObjectTemplate : public SharedConstructionContractObjectTemplate
{
public:
    explicit ClientConstructionContractObjectTemplate(const std::string &filename);
    virtual ~ClientConstructionContractObjectTemplate();
    static void install(bool allowDefaultTemplateParams = false);
    virtual Object *createObject() const;
    static ObjectTemplate *create(const std::string &filename);
    static bool getAllowDefaultTemplateParams();          // the flag install() stored (the original keeps it in a global that the Shared template accessors read)
    static const unsigned originalTemplateSize = 0x368;

private:
    ClientConstructionContractObjectTemplate(const ClientConstructionContractObjectTemplate &);
    ClientConstructionContractObjectTemplate &operator=(const ClientConstructionContractObjectTemplate &);
};

#endif
