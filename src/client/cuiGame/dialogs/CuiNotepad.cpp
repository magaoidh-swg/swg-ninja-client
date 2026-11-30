// CuiNotepad.cpp -- see CuiNotepad.h.
#include "CuiNotepad.h"

#include "CuiDialogsHost.h"
#include "CuiDialogsUtil.h"
#include "CuiManager.h"
#include "UIPage.h"
#include "UIText.h"

#include <algorithm>
#include <cstdio>
#include <vector>

CuiNotepad::CuiNotepad(UIPage &page)
: CuiMediator("CuiNotepad", page),
  UIEventCallback(),
  m_text(nullptr)
{
    setState(MS_closeable);                                                          // states |= 4
    getCodeDataObject(TUIText, m_text, "text", false);                               // Fatal "Unable to find CodeData object '%s' from '%s'"
    CuiDialogsUtil::clearText(*m_text);
}

CuiNotepad::~CuiNotepad()
{
}

std::string CuiNotepad::getNotesPath()
{
    std::string directory;
    if (!CuiDialogsHost::get().getProfileDirectoryName(directory))
        return std::string();
    return std::string("profiles/") + directory + "/" + "notes.txt";
}

// the file part
bool CuiNotepad::loadNotes(const std::string &path, Unicode::String &text)
{
    text.clear();
    std::FILE *const file = std::fopen(path.c_str(), "rb");                          // the original opens with "r"
    if (!file)
        return false;
    std::fseek(file, 0, SEEK_END);
    long length = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    if (length < 0)
        length = 0;
    if (length > 0x200001)
        length = 0x200001;
    std::vector<unsigned char> buffer(static_cast<size_t>(length) + 1, 0);           // zero filled
    if (length > 0)
        std::fread(&buffer[0], 1, static_cast<size_t>(length), file);
    std::fclose(file);

    if (buffer[0] == 0xff)                                                           // 16 bit text after the marker
    {
        size_t units = 0;
        while (static_cast<size_t>(1 + (units + 1) * 2) <= buffer.size() && (buffer[1 + units * 2] || buffer[2 + units * 2]))
            ++units;
        for (size_t i = 0; i < units; ++i)
            text.push_back(static_cast<Unicode::String::value_type>(buffer[1 + i * 2] | (buffer[2 + i * 2] << 8)));
    }
    else
    {
        for (size_t i = 0; i < buffer.size() && buffer[i]; ++i)                      // narrow to wide up to the NUL
            text.push_back(static_cast<Unicode::String::value_type>(buffer[i]));
    }
    return true;
}

// the file part
bool CuiNotepad::saveNotes(const std::string &path, const Unicode::String &text)
{
    std::FILE *const file = std::fopen(path.c_str(), "wb");                          // the original opens with "w"
    if (!file)
        return false;
    bool wide = false;
    for (size_t i = 0; i < text.size(); ++i)
        if (text[i] > 0xff)
        {
            wide = true;
            break;
        }
    if (!wide)
    {
        std::string narrow;
        for (size_t i = 0; i < text.size(); ++i)
            narrow.push_back(static_cast<char>(text[i]));
        const size_t length = std::min<size_t>(narrow.size(), 0x100000);
        if (length)
            std::fwrite(narrow.data(), 1, length, file);
    }
    else
    {
        const size_t length = std::min<size_t>(text.size() * 2, 0x200000);
        const unsigned char marker = 0xff;
        std::fwrite(&marker, 1, 1, file);
        for (size_t i = 0; i * 2 < length; ++i)
        {
            const unsigned char bytes[2] = { static_cast<unsigned char>(text[i] & 0xff), static_cast<unsigned char>(text[i] >> 8) };
            std::fwrite(bytes, 1, 2, file);
        }
    }
    std::fclose(file);
    return true;
}

void CuiNotepad::performActivate()
{
    CuiManager::requestPointer(true);
    const std::string path = getNotesPath();
    if (path.empty())
        return;
    Unicode::String text;
    if (loadNotes(path, text))
    {
        CuiDialogsUtil::clearText(*m_text);
        m_text->SetLocalText(text);
    }
}

void CuiNotepad::performDeactivate()
{
    CuiManager::requestPointer(false);
    const std::string path = getNotesPath();
    if (path.empty())
        return;
    saveNotes(path, m_text->GetLocalText());
}
