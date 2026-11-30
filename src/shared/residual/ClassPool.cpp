// ClassPool.cpp -- see ClassPool.h.
#include "ClassPool.h"

#include "ExitChain.h"
#include "MemoryBlockManager.h"

#include <array>
#include <cstring>
#include <memory>
#include <new>
#include <utility>

namespace residual
{
    namespace
    {
        const ClassPoolSpec kSpecs[] = {
#include "MbmClassTable.inc"
        };
        constexpr std::size_t kCount = sizeof(kSpecs) / sizeof(kSpecs[0]);

        const ClassPoolRegistration kRegistrations[] = {
#include "MbmRegistrationTable.inc"
        };
        constexpr std::size_t kRegistrationCount = sizeof(kRegistrations) / sizeof(kRegistrations[0]);

        // ExitChain callbacks are plain void(*)() pointers: one trampoline per table entry (the originals are per-class functions).
        std::array<std::unique_ptr<ClassPool>, kCount> &pools()
        {
            static std::array<std::unique_ptr<ClassPool>, kCount> instance = [] {
                std::array<std::unique_ptr<ClassPool>, kCount> a;
                for (std::size_t i = 0; i < kCount; ++i)
                    a[i].reset(new ClassPool(kSpecs[i]));
                return a;
            }();
            return instance;
        }

        template <std::size_t I>
        void removeTrampoline()
        {
            pools()[I]->remove();
        }

        typedef void (*Callback)();

        template <std::size_t... I>
        std::array<Callback, sizeof...(I)> makeTrampolines(std::index_sequence<I...>)
        {
            return {{ &removeTrampoline<I>... }};
        }

        const std::array<Callback, kCount> &trampolines()
        {
            static const std::array<Callback, kCount> instance = makeTrampolines(std::make_index_sequence<kCount>());
            return instance;
        }
    }

    ClassPool::~ClassPool() {}

    // C::install (plain): operator new(0x10) / MemoryBlockManager(name, shared, size, perBlock, min, max) / store the pointer; the classes whose
    // install also hooks the exit chain (e.g. DeltasMessage, StaticCallbackEntry) call ExitChain::add(remove, name, prio, always).
    void ClassPool::createManager()
    {
        manager_ = new MemoryBlockManager(spec_->managerName, spec_->shared, spec_->elementSize, spec_->elementsPerBlock,
                                          spec_->minimumBlocks, spec_->maximumBlocks);
        if (spec_->exitChainName && !spec_->wrapperAddr)
            addExitChainEntry();
    }

    void ClassPool::addExitChainEntry()
    {
        const std::size_t index = static_cast<std::size_t>(spec_ - kSpecs);
        ExitChain::add(trampolines()[index], spec_->exitChainName, spec_->exitChainPriority, spec_->exitChainAlways);
    }

    // The wrapper (e.g. MessageQueueSitOnObject, MessageQueueCombatDamage)
    //   createManager(); ControllerMessageFactory::register(id, pack, unpack, clientSends) for every message id of the class;
    //   ExitChain::add(<jmp remove>, "<class>::remove", 0, false)
    // The factory itself is a static table in src/shared/network/messages/controller (one row per registration, see classPoolRegistration()).
    void ClassPool::install()
    {
        createManager();
        if (spec_->wrapperAddr)
        {
            registered_ = spec_->registrationCount > 0;
            addExitChainEntry();
        }
    }

    // C::remove: if (mbm) { mbm->~MemoryBlockManager(); operator delete(mbm); } mbm = 0;
    void ClassPool::remove()
    {
        if (manager_)
            delete manager_;
        manager_ = nullptr;
        registered_ = false;
    }

    // C::operator new(size_t): mbm->allocate(false)
    void *ClassPool::allocate()
    {
        return manager_->allocate(false);
    }

    // C::operator delete(void *): [if (p)] mbm->free(p)
    void ClassPool::free(void *element)
    {
        if (spec_->deleteChecksNull && !element)
            return;
        manager_->free(element);
    }

    std::size_t classPoolCount() { return kCount; }
    std::size_t classPoolRegistrationCount() { return kRegistrationCount; }
    const ClassPoolRegistration &classPoolRegistration(std::size_t index) { return kRegistrations[index]; }
    ClassPool &classPool(std::size_t index) { return *pools()[index]; }

    ClassPool *findClassPool(const char *className)
    {
        for (std::size_t i = 0; i < kCount; ++i)
            if (std::strcmp(kSpecs[i].className, className) == 0)
                return pools()[i].get();
        return nullptr;
    }

    void installAllClassPools()
    {
        for (std::size_t i = 0; i < kCount; ++i)
            if (!pools()[i]->installed())
                pools()[i]->install();
    }

    void removeAllClassPools()
    {
        for (std::size_t i = 0; i < kCount; ++i)
            pools()[i]->remove();
    }
}
