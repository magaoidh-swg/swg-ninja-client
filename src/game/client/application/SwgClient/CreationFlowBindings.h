// Application-owned services of the original character-creation wizard.
#ifndef SWG_CREATION_FLOW_BINDINGS_H
#define SWG_CREATION_FLOW_BINDINGS_H
#include <string>
class ConfigFile;
class TreeFile;
namespace CreationFlowBindings
{
    void install(const ConfigFile &config, const TreeFile *files);
    void remove();
    bool isInstalled();
    void transition(const std::string &from, const std::string &to);
}
#endif
