// ClassPool.h -- the per-class MemoryBlockManager pools of SwgClient_r (MEMORY_BLOCK_MANAGER_IMPLEMENTATION_WITH_INSTALL).
//
//
// The controller message classes (MessageQueue*, ImageDesign*, DroidCommandProgrammingMessage, ...) have one more function: the install wrapper
//     C::install()   createManager(); ControllerMessageFactory::register(id, packFn, unpackFn, clientSends) [once per message id];
//                    ExitChain::add(<jmp C::remove>, "C::remove", 0, false)
// ClassPoolSpec::wrapperAddr / firstRegistration / registrationCount describe it; the ControllerMessageFactory itself is the static registration
// table of src/shared/network/messages/controller, ClassPoolRegistration only records what the wrapper registers.
//
// Differential evidence: the ORIGINAL install (or wrapper) / new / placement new / delete / remove of every entry was run
// from the mapped image next to ClassPool and the manager's name, element size, sharing, allocation order and reuse order were compared;
// for the wrappers the registrations were read back from the original ControllerMessageFactory maps and the exit chain entry from the original's
// PerThreadData block.
#ifndef SWG_RESIDUAL_CLASSPOOL_H
#define SWG_RESIDUAL_CLASSPOOL_H

#include <cstddef>
#include <cstdint>

class MemoryBlockManager;

namespace residual
{
    struct ClassPoolSpec
    {
        const char *className;
        const char *managerName;     // the literal handed to the MemoryBlockManager constructor
        bool shared;
        int elementSize;
        int elementsPerBlock;
        int minimumBlocks;
        int maximumBlocks;
        uint32_t poolGlobal;         // the original's DAT_ address of the manager pointer
        uint32_t installAddr, removeAddr, newAddr, placementNewAddr, deleteAddr;   // placementNewAddr == 0: the class has none
        bool deleteChecksNull;       // operator delete tests the pointer before freeing
        const char *exitChainName;   // non-null: the install registers a remove callback with ExitChain under this name
        int exitChainPriority;
        bool exitChainAlways;
        uint32_t exitChainCallback;  // address of that callback: the remove function itself, or a `jmp remove` thunk (wrapper classes)
        uint32_t wrapperAddr;        // 0, or the install wrapper (createManager + ControllerMessageFactory::register calls + ExitChain::add)
        int firstRegistration;       // index of the class's first entry in the registration table
        int registrationCount;
    };

    // One ControllerMessageFactory::register(id, packFn, unpackFn, clientSends) call made by an install wrapper. The pack / unpack
    // functions are named by address; the payload classes and the factory itself are in src/shared/network/messages/controller.
    struct ClassPoolRegistration
    {
        const char *className;
        int messageId;
        uint32_t packAddr, unpackAddr;
        bool clientSends;
    };

    // The pool of one class. The spec array is static; one ClassPool per spec lives in the registry.
    class ClassPool
    {
    public:
        explicit ClassPool(const ClassPoolSpec &spec) : spec_(&spec), manager_(nullptr), registered_(false) {}
        ~ClassPool();   // does not run remove(): like the original, a pool that was never removed leaks to process exit

        const ClassPoolSpec &spec() const { return *spec_; }
        bool installed() const { return manager_ != nullptr; }
        MemoryBlockManager *manager() const { return manager_; }

        // C::install in its plain form (the function the macro emits): creates the manager; install functions that also hook the exit chain
        // (DeltasMessage, StaticCallbackEntry, ...) do that here.
        void createManager();
        // The outermost install of the class: for the controller message classes the wrapper (createManager, the factory registrations, the exit
        // chain entry "<class>::remove"); for every other class the same as createManager().
        void install();
        bool messageRegistered() const { return registered_; }
        void remove();                  // C::remove
        void *allocate();               // C::operator new(size_t)
        static void *place(void *p) { return p; }   // C::operator new(size_t, void *)
        void free(void *element);       // C::operator delete

    private:
        ClassPool(const ClassPool &);
        ClassPool &operator=(const ClassPool &);
        void addExitChainEntry();

        const ClassPoolSpec *spec_;
        MemoryBlockManager *manager_;   // the original's global at spec().poolGlobal
        bool registered_;               // the wrapper's ControllerMessageFactory::register calls have run
    };

    std::size_t classPoolRegistrationCount();
    const ClassPoolRegistration &classPoolRegistration(std::size_t index);

    std::size_t classPoolCount();
    ClassPool &classPool(std::size_t index);                    // index into MbmClassTable.inc order
    ClassPool *findClassPool(const char *className);            // nullptr when the class is not in the table
    void installAllClassPools();                                // calls install() on every pool that is not installed
    void removeAllClassPools();
}

#endif
