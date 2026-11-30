// ForceFeedbackEffectTemplateList.h -- named cache of force feedback effect templates.
#ifndef SWG_CLIENT_DIRECTINPUT_FORCEFEEDBACKEFFECTTEMPLATELIST_H
#define SWG_CLIENT_DIRECTINPUT_FORCEFEEDBACKEFFECTTEMPLATELIST_H

#include <functional>
#include <string>

class ForceFeedbackEffectTemplate;

class ForceFeedbackEffectTemplateList
{
    friend class ForceFeedbackEffectTemplate;
public:
    // TreeFile::getPathName(file, buffer, bufferSize): logical name -> on-disk path, false (buffer[0] = 0) when the file is not a loose file
    typedef std::function<bool(const char *file, char *buffer, int bufferSize)> PathNameFunction;
    static void setPathNameFunction(const PathNameFunction &f);

    static void install();
    static void remove();
    static const ForceFeedbackEffectTemplate *fetch(const std::string &fileName, bool fireAndForget = true);
    static const ForceFeedbackEffectTemplate *fetch(const ForceFeedbackEffectTemplate *effectTemplate);
    static void release(const ForceFeedbackEffectTemplate *effectTemplate);
    static bool isInstalled();

private:
    static void addNamedForceFeedbackEffectTemplate(ForceFeedbackEffectTemplate *effectTemplate);
    static bool removeForceFeedbackEffectTemplate(ForceFeedbackEffectTemplate *effectTemplate);

    ForceFeedbackEffectTemplateList();
    ForceFeedbackEffectTemplateList(const ForceFeedbackEffectTemplateList &);
    ForceFeedbackEffectTemplateList &operator=(const ForceFeedbackEffectTemplateList &);
};

#endif
