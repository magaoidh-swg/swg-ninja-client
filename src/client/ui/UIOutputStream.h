// UIOutputStream.h -- the UI library's diagnostic log stream (the original writes to "ui.log" in the current directory).
#ifndef SWG_CLIENT_UI_UIOUTPUTSTREAM_H
#define SWG_CLIENT_UI_UIOUTPUTSTREAM_H

#include "UIString.h"

#include <cstdio>
#include <functional>
#include <string>

class UIOutputStream
{
public:
    typedef std::function<void(const std::string &)> Sink;

    UIOutputStream();
    ~UIOutputStream();

    UIOutputStream &operator<<(const char *s);
    UIOutputStream &operator<<(const std::string &s);
    UIOutputStream &operator<<(const UIString &s);
    UIOutputStream &operator<<(char c);
    UIOutputStream &operator<<(int i);
    UIOutputStream &operator<<(unsigned long i);
    void flush();

    // Redirect everything (nullptr restores the default ui.log sink).
    static void setSink(Sink sink);
    static void ExplicitDestroy();

private:
    UIOutputStream(const UIOutputStream &);
    UIOutputStream &operator=(const UIOutputStream &);
    void write(const std::string &s);
    FILE *m_file;
};

UIOutputStream *GetUIOutputStream();

#endif
