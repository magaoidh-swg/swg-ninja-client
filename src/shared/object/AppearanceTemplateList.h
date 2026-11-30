// AppearanceTemplateList.h -- the global cache of AppearanceTemplates (reference counted, optionally kept alive for a while after the last release).
//
//
// RECONSTRUCTION ADAPTER: the original reads files through the global TreeFile / Iff::open.  The reconstructed TreeFile is an object, so the
// list takes a FileProvider (set it once, or call setTreeFile).
#ifndef SWG_SHARED_OBJECT_APPEARANCETEMPLATELIST_H
#define SWG_SHARED_OBJECT_APPEARANCETEMPLATELIST_H

#include "Tag.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

class Appearance;
class AppearanceTemplate;
class Iff;
class TreeFile;

class AppearanceTemplateList
{
public:
    typedef AppearanceTemplate *(*CreateFunction)(const char *fileName, Iff *iff);

    struct FileProvider
    {
        bool (*exists)(const char *path);                                    // TreeFile::exists
        bool (*readFile)(const char *path, std::vector<uint8_t> &data);      // Iff::open(path, true)
        bool (*isLoggingFiles)();                                            // TreeFile::isLoggingFiles
        void (*touchFile)(const char *path);                                 // TreeFile::open(path, PriorityData, true) + delete (logging only)
    };
    static void setFileProvider(const FileProvider *provider);   // NULL restores "no files"
    static void setTreeFile(const TreeFile *treeFile);          // provider backed by TreeFile::exists / ::open
    static bool fileExists(const char *path);

    static void install(bool useTimedTemplates, bool ensureDefaultAppearanceExists);
    static bool isInstalled();
    static void remove();

    static void assignBinding(Tag tag, CreateFunction createFunction);
    static void setUnboundBindingFunction(CreateFunction createFunction);   // reconstruction hook: the creator for tags without a binding (default: Fatal)
    static void removeBinding(Tag tag);
    static bool hasBinding(Tag tag);

    static void update(float elapsedTime);
    static void setAllowTimedTemplates(bool allow);
    static void garbageCollect();

    static const AppearanceTemplate *fetch(const char *fileName);
    static const AppearanceTemplate *fetch(const AppearanceTemplate *appearanceTemplate);
    static const AppearanceTemplate *fetch(Iff *iff);
    static const AppearanceTemplate *fetchNew(AppearanceTemplate *appearanceTemplate);
    static void release(const AppearanceTemplate *appearanceTemplate);
    static Appearance *createAppearance(const char *fileName);
    static const char *getDefaultAppearanceTemplateName();

    // ---- inspection (test support; the original has debugReport() for the same purpose) ----
    static size_t getBindingCount();
    static size_t getNamedTemplateCount();
    static size_t getAnonymousTemplateCount();
    static size_t getTimedTemplateCount();
    static size_t getRedirectorCount();
    static const char *getRedirectTarget(const char *redirectorFileName);   // NULL when not in the redirector map

    // ---- reconstruction diagnostics (the original falls back to the default appearance silently) ----
    // Every request the default appearance answers: fetch(const char *) for a missing or empty name, SkeletalAppearanceTemplate::createAppearance
    // for a template with missing assets.  The observer (the client logs an [appdiag] line) is told once per (reason, name).
    typedef void (*DefaultFallbackObserver)(const char *requestedName, const char *reason);
    static void setDefaultFallbackObserver(DefaultFallbackObserver observer);
    static void noteDefaultFallback(const char *requestedName, const char *reason);
    static int getDefaultFallbackCount();                                              // every request since the last clear
    static const std::map<std::string, int> &getDefaultFallbacks();                    // "<reason>: <name>" -> requests
    static void clearDefaultFallbacks();
    // the template the default appearance name resolves to (appearance/defaultappearance.apt -> its redirect target)
    static bool isDefaultAppearanceTemplate(const AppearanceTemplate *appearanceTemplate);
};

#endif
