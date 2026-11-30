// SwgCuiMediatorFactorySetup.h -- registers every SwgCui screen with the CuiMediatorFactory (name -> Constructor<T>(page path, duplicateOnly)).
//
// The ordered list of the registrations is data (SwgCuiMediatorRegistrations.cpp).  install() walks it: a registration whose
// screen is implemented is made by the registration function of its library (the libraries linked here are called directly; the others are bound with
// addPackageRegistrar by the application); the rest are pending and listed by getPendingNames().  A pending registration is logged once as UNIMPLEMENTED; the factory
// then answers null for the name (CuiMediatorFactory::get / activate return null for an unregistered name), which every caller tolerates.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUIMEDIATORFACTORYSETUP_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_SWGCUIMEDIATORFACTORYSETUP_H

#include <cstddef>
#include <string>
#include <vector>

namespace SwgCuiMediatorFactorySetup
{
    struct Registration
    {
        const char *name;              // the CuiMediatorFactory name
        const char *path;              // the page below the UI root ("DO NOT USE" for the pages that do not exist)
        bool duplicateOnly;            // Constructor<T> +4: a workspace window (every activation makes a copy of the page)
        const char *mediatorClass;     // the screen class
        unsigned constructorVtable;    // the vtable of CuiMediatorFactory::Constructor<mediatorClass>
    };

    // the 94 registrations, in the order of its calls
    size_t getRegistrationCount();
    const Registration &getRegistration(size_t index);
    const Registration *findRegistration(const char *name);

    // Idempotent for the registrations that are already in the factory (the factory keeps the first constructor of a name).
    void install();
    void remove();
    bool isInstalled();

    // A registration function of a screen library that is not linked into this library (the application adds it before install); it makes its addConstructor calls itself.
    typedef void (*Registrar)();
    void addPackageRegistrar(Registrar registrar);
    void clearPackageRegistrars();

    // The registrations of the table that have no constructor in the factory after install (the screens that are not implemented yet).
    std::vector<std::string> getPendingNames();
}

#endif
