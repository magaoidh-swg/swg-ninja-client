// UIOutputStream.cpp -- see UIOutputStream.h.
#include "UIOutputStream.h"

namespace
{
    UIOutputStream *s_instance = nullptr;
    UIOutputStream::Sink s_sink;
}

UIOutputStream::UIOutputStream() : m_file(nullptr)
{
    // fopen("ui.log", mode); the failure message goes through the engine debug print (not available here)
    if (!s_sink)
        m_file = std::fopen("ui.log", "w");
}

UIOutputStream::~UIOutputStream()
{
    if (m_file)
    {
        std::fclose(m_file);
        m_file = nullptr;
    }
}

void UIOutputStream::write(const std::string &s)
{
    if (s_sink)
        s_sink(s);
    else if (m_file)
        std::fputs(s.c_str(), m_file);
}

UIOutputStream &UIOutputStream::operator<<(const char *s) { write(s ? s : ""); return *this; }
UIOutputStream &UIOutputStream::operator<<(const std::string &s) { write(s); return *this; }
UIOutputStream &UIOutputStream::operator<<(const UIString &s) { write(UIUnicode::wideToNarrow(s)); return *this; }
UIOutputStream &UIOutputStream::operator<<(char c) { write(std::string(1, c)); return *this; }

UIOutputStream &UIOutputStream::operator<<(int i)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", i);
    write(buf);
    return *this;
}

UIOutputStream &UIOutputStream::operator<<(unsigned long i)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%lu", i);
    write(buf);
    return *this;
}

void UIOutputStream::flush()
{
    if (m_file)
        std::fflush(m_file);
}

void UIOutputStream::setSink(Sink sink) { s_sink = std::move(sink); }

void UIOutputStream::ExplicitDestroy()
{
    delete s_instance;
    s_instance = nullptr;
}

UIOutputStream *GetUIOutputStream()
{
    if (!s_instance)
        s_instance = new UIOutputStream;
    return s_instance;
}
