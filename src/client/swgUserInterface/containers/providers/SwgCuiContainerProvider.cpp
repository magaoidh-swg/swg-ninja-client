// SwgCuiContainerProvider.cpp -- see SwgCuiContainerProvider.h.
#include "SwgCuiContainerProvider.h"

SwgCuiContainerProvider::SwgCuiContainerProvider() : m_contentDirty(true), m_providerDirty(true), m_filter(nullptr) {}

SwgCuiContainerProvider::~SwgCuiContainerProvider()
{
    m_filter = nullptr;
}

ClientObject *SwgCuiContainerProvider::getContainerObject() { return nullptr; }
const ClientObject *SwgCuiContainerProvider::getContainerObject() const { return nullptr; }

const std::string &SwgCuiContainerProvider::getSlotName() const
{
    static const std::string emptyStr;
    return emptyStr;
}

void SwgCuiContainerProvider::setContainerObject(ClientObject *, const std::string &) {}
void SwgCuiContainerProvider::setObjectSorting(const IntVector &) {}
void SwgCuiContainerProvider::onOpeningAndClosing(bool) {}
bool SwgCuiContainerProvider::handleDragOver(const CuiDragInfo &, bool &) { return false; }
bool SwgCuiContainerProvider::handleDrop(const CuiDragInfo &) { return false; }
bool SwgCuiContainerProvider::handleDragStart(const CuiDragInfo &) { return false; }
int SwgCuiContainerProvider::getTotalVolume() const { return 0; }
int SwgCuiContainerProvider::getCurrentVolume() const { return 0; }
int SwgCuiContainerProvider::getTotalVolumeLimitedByParents() const { return 0; }
void SwgCuiContainerProvider::applyStates() {}
