// TextIterator.h -- walks a string that carries inline UI escape codes and exposes the printable characters.
//
#ifndef SWG_SHARED_GAME_PACKAGING_TEXTITERATOR_H
#define SWG_SHARED_GAME_PACKAGING_TEXTITERATOR_H

#include "Unicode.h"

class TextIterator
{
public:
    explicit TextIterator(const Unicode::String &text);

    void setRawText(const Unicode::String &text);
    const Unicode::String &getRawText() const { return m_rawText; }
    Unicode::String getPrintableText();

    void insertTextAtFirstPrintablePosition(const Unicode::String &text);
    void insertTextAtPrintablePosition(int position, const Unicode::String &text);
    void insertCurrentColorCodeAtPrintablePosition(int position);
    void appendText(const Unicode::String &text);

private:
    void skipUnPrintable();
    Unicode::unicode_char_t at(size_t index) const { return index < m_rawText.size() ? m_rawText[index] : 0; }

    TextIterator();
    TextIterator &operator=(const TextIterator &);

    Unicode::String m_rawText;
    Unicode::String m_currentColorCode;
    int m_rawIndex;
    size_t m_iter;                       // index of m_iterPrintableIndex into m_rawText
};

#endif
