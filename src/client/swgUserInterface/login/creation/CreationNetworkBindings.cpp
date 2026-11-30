// Active creature watcher of SwgCuiAvatarCreationHelper::setCreature.
#include "CreationNetworkBindings.h"
#include "SwgCuiCreationHost.h"
#include "Object.h"
#include "Watcher.h"

namespace
{
    bool s_installed = false;
    SwgCuiCreationHost::Services s_previous;
}
void CreationNetworkBindings::install()
{
    if (s_installed) return;
    auto &h = SwgCuiCreationHost::services();
    s_previous = h;
    // The helper passes engine CreatureObject handles here. Watcher<Object> has
    // identical target/list semantics and avoids importing the game class layer.
    h.createCreatureWatcher = [](void *p) -> void * { return new Watcher<Object>(static_cast<Object *>(p)); };
    h.getWatchedCreature = [](const void *p) -> void * { return static_cast<const Watcher<Object> *>(p)->getPointer(); };
    h.destroyCreatureWatcher = [](void *p) { delete static_cast<Watcher<Object> *>(p); };
    h.getCreatureNetworkId = [](const void *p) { return static_cast<const Object *>(p)->getNetworkId().getValue(); };
    h.setCreatureNetworkId = [](void *p, int64_t id) { static_cast<Object *>(p)->setNetworkId(NetworkId(id)); };
    s_installed = true;
}
void CreationNetworkBindings::remove()
{
    if (!s_installed) return;
    auto &h = SwgCuiCreationHost::services();
    h.createCreatureWatcher = s_previous.createCreatureWatcher;
    h.getWatchedCreature = s_previous.getWatchedCreature;
    h.destroyCreatureWatcher = s_previous.destroyCreatureWatcher;
    h.getCreatureNetworkId = s_previous.getCreatureNetworkId;
    h.setCreatureNetworkId = s_previous.setCreatureNetworkId;
    s_previous = SwgCuiCreationHost::Services();
    s_installed = false;
}
bool CreationNetworkBindings::isInstalled() { return s_installed; }
