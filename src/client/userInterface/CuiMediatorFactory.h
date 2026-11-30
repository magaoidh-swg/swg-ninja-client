// CuiMediatorFactory.h -- the name -> mediator constructor registry and the "activate / deactivate by name" entry points every SwgCui screen goes through.
//
// ConstructorBase vtable (e.g. Constructor<SwgCuiQuestJournal>): 0 get  1 create  2 createInto  3 getTypeId
//   4 deleting destructor  5 detachMediator.  Object layout: +4 bool duplicateOnly  +8 std::string path  +0x14 CuiMediator *mediator.
#ifndef SWG_CLIENT_USERINTERFACE_CUIMEDIATORFACTORY_H
#define SWG_CLIENT_USERINTERFACE_CUIMEDIATORFACTORY_H

#include "CuiMediator.h"
#include "Fatal.h"
#include "UIManager.h"
#include "UIPage.h"

#include <string>
#include <typeinfo>
#include <vector>

class CuiMediatorFactory
{
public:
    class ConstructorBase
    {
    public:
        ConstructorBase(bool duplicateOnly, const std::string &path) : m_duplicateOnly(duplicateOnly), m_path(path) {}
        virtual CuiMediator *get(bool create = true) = 0;                    // slot 0
        virtual CuiMediator *create(UIPage &page) const = 0;                 // slot 1
        virtual CuiMediator *createInto(UIPage &page) const = 0;             // slot 2
        virtual const std::type_info &getTypeId() const = 0;                 // slot 3
        virtual ~ConstructorBase() {}                                        // slot 4
        virtual void detachMediator() = 0;                                   // slot 5
        bool isDuplicateOnly() const { return m_duplicateOnly; }
        const std::string &getPath() const { return m_path; }               // the page path (the original keeps it at +8 of the base-and-derived object)

    protected:
        bool m_duplicateOnly;                                                // +4
        std::string m_path;                                                  // +8

    private:
        ConstructorBase(const ConstructorBase &);
        ConstructorBase &operator=(const ConstructorBase &);
    };

    template <typename T> class Constructor : public ConstructorBase
    {
    public:
        explicit Constructor(const std::string &path, bool duplicateOnly = false) : ConstructorBase(duplicateOnly, path), m_mediator(nullptr) {}

        // the single shared mediator, created from the page at `path` below the UI root on first use
        virtual CuiMediator *get(bool create = true)
        {
            if (!m_mediator && create)
            {
                UIPage *const root = UIManager::gUIManager().GetRootPage();
                UIPage *const page = root ? dynamic_cast<UIPage *>(root->GetObjectFromPath(m_path.c_str(), TUIPage)) : nullptr;
                if (!page)
                    Fatal("CuiMediatorFactory_Constructor null page [%s]", m_path.c_str());
                m_mediator = this->create(*page);                           // vtable +4
                m_mediator->fetch();
            }
            return m_mediator;
        }

        virtual CuiMediator *create(UIPage &page) const { return new T(page); }

        // a duplicate of the page at `path` below `page` (UIPage::DuplicateInto)
        virtual CuiMediator *createInto(UIPage &page) const
        {
            UIPage *const dupe = duplicateInto(page, m_path.c_str());
            return new T(*dupe);
        }

        virtual const std::type_info &getTypeId() const { return typeid(T); }

        virtual ~Constructor() { detachMediator(); }

        virtual void detachMediator()
        {
            if (m_mediator)
                m_mediator->release();
            m_mediator = nullptr;
        }

    private:
        CuiMediator *m_mediator;
    };

    static void install();
    static void remove();
    static bool isInstalled() { return ms_installed; }

    static ConstructorBase *findConstructor(const char *namePtr);
    static CuiMediator *create(const char *namePtr, UIPage &page);
    static CuiMediator *get(const char *namePtr, bool create = true);

    template <typename T> static T *getType(const char *namePtr) { return dynamic_cast<T *>(get(namePtr)); }

    static bool isValidName(const char *namePtr);
    static CuiMediator *activate(const char *namePtr, const char *previousMediatorNamePtr = nullptr, bool create = true);
    static bool deactivate(const char *namePtr, bool create = true);
    static bool toggle(const char *namePtr);
    static void deactivateAll();
    static bool attemptRelease(const char *namePtr);
    static void addConstructor(const char *namePtr, ConstructorBase *constructor);   // the factory owns the constructor

    static void getMediatorNames(std::vector<std::string> &result);
    static void getMediators(std::vector<CuiMediator *> &result);
    static bool findMediatorCanonicalName(const std::string &name, std::string &canonicalName);

    static CuiMediator *activateInWorkspace(const char *namePtr, bool ignoreExisting = false, bool settingsAutoSizeLocation = true);
    static CuiMediator *deactivateInWorkspace(const char *namePtr);
    static CuiMediator *toggleInWorkspace(const char *namePtr);
    static CuiMediator *getInWorkspace(const char *namePtr, bool create = false, bool ignoreExisting = false, bool settingsAutoSizeLocation = true);

    static bool test(std::string &result);
    static void clearActivatedThisFrame();

    // UIPage::DuplicateInto: the copy of the page at `path` below `parent`, added to `parent` on top and linked; null (and a ui.log line) when
    // there is no such page
    static UIPage *duplicateInto(UIPage &parent, const char *path);

private:
    static void deleteMediators();
    static bool ms_installed;
};

#endif
