// SetupText.h -- string and text-file helpers of SwgClientSetup (SWGEmu_Setup.exe, "SwgClientSetup MFC Application" 0.0.171.845).
//
// The original is a Unicode MFC 8.0 (Visual Studio 2005) application with MFC and the CRT linked statically. Its application code works on
// ATL::CStringT<wchar_t> and MFC's CStdioFile. Those are library classes and are not reconstructed; this file provides the few operations the
// application code relies on, with the exact semantics of the library calls they replace:
//   * CStringT::Left / Right / Mid / Find clamp their arguments (never throw, never read out of range);
//   * CStringT::TrimLeft / TrimRight use iswspace;
//   * CStdioFile opened with typeText reads and writes through the CRT's text-mode stdio (fgetws / fputws on an ANSI stream in the "C" locale:
//     one byte per character, "\n" <-> "\r\n"). The original never calls setlocale, so the "C" locale is what it ran with.
//   * the original's _wtoi is wcstol(s, 0, 10).
#ifndef SWG_CLIENT_SETUP_SETUP_TEXT_H
#define SWG_CLIENT_SETUP_SETUP_TEXT_H

#include <cstdio>
#include <string>

namespace SetupText
{
    // CStringT semantics -------------------------------------------------------------------------------------------------------------
    int find(const std::wstring &s, const wchar_t *sub, int start = 0);         // CStringT::Find(LPCWSTR, int)
    int find(const std::wstring &s, wchar_t ch, int start = 0);                 // CStringT::Find(wchar_t, int)
    int reverseFind(const std::wstring &s, wchar_t ch);                         // CStringT::ReverseFind
    std::wstring left(const std::wstring &s, int count);                        // CStringT::Left
    std::wstring right(const std::wstring &s, int count);                       // CStringT::Right
    std::wstring mid(const std::wstring &s, int first, int count);              // CStringT::Mid(int, int)
    std::wstring mid(const std::wstring &s, int first);                         // CStringT::Mid(int)
    std::wstring removeChar(const std::wstring &s, wchar_t ch);                 // CStringT::Remove
    std::wstring trimLeft(const std::wstring &s);                               // CStringT::TrimLeft
    std::wstring trimRight(const std::wstring &s);                              // CStringT::TrimRight
    std::wstring format(const wchar_t *fmt, ...);                               // CStringT::Format
    int toInt(const std::wstring &s);                                           // _wtoi as linked into the original (wcstol base 10)

    // conversions used by the reporting code ------------------------------------------------------------------------------------------
    std::wstring fromUtf8(const char *text);
    std::string toAnsi(const std::wstring &text);

    // MFC CStdioFile, text mode --------------------------------------------------------------------------------------------------------
    class TextFile
    {
    public:
        enum Mode
        {
            Read,     // CFile::modeRead | CFile::typeText                              (0x4000)
            Write,    // CFile::modeCreate | CFile::modeWrite | CFile::typeText          (0x5001)
            Append    // CFile::modeCreate | modeNoTruncate | modeWrite | typeText, then SeekToEnd (0x7001)
        };

        TextFile();
        ~TextFile();
        TextFile(const TextFile &) = delete;
        TextFile &operator=(const TextFile &) = delete;

        bool open(const std::wstring &path, Mode mode);
        void close();
        bool isOpen() const { return m_file != nullptr; }

        // CStdioFile::ReadString(CString &): reads one line in chunks of 128 characters, drops a trailing '\n', returns false at end of file
        bool readString(std::wstring &line);
        // CStdioFile::WriteString(LPCWSTR); returns false when the CRT rejects a character (the original would throw a CFileException there)
        bool writeString(const std::wstring &text);

    private:
        FILE *m_file;
    };

    // CFile::Open(..., CFile::modeRead) only checks that the file can be opened (used for the crash-report attachments)
    bool fileExists(const std::wstring &path);
}

#endif
