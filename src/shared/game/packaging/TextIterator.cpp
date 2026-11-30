// TextIterator.cpp -- see TextIterator.h.
#include "TextIterator.h"

TextIterator::TextIterator(const Unicode::String &text)
    : m_rawText(text), m_currentColorCode(), m_rawIndex(0), m_iter(0)
{
}

void TextIterator::setRawText(const Unicode::String &text)
{
    if (&text != &m_rawText)
        m_rawText = text;
}

void TextIterator::skipUnPrintable()
{
    const size_t end = m_rawText.size();
    while (m_iter != end)
    {
        if (m_rawText[m_iter] != '\\')
            return;

        ++m_iter;
        ++m_rawIndex;
        const Unicode::unicode_char_t escape = at(m_iter);
        if (escape == '#')
        {
            ++m_iter;
            ++m_rawIndex;
            if (m_iter != end)
            {
                if (at(m_iter) == '.')
                {
                    // \#. : default colour
                    ++m_iter;
                    ++m_rawIndex;
                }
                else if (at(m_iter) == 'p')
                {
                    // \#p<palette entry> : up to and including the next space
                    ++m_iter;
                    ++m_rawIndex;
                    do
                    {
                        if (m_iter == end)
                            break;
                        ++m_iter;
                        ++m_rawIndex;
                    } while (at(m_iter) != ' ');
                }
                else
                {
                    // colour code: remembered as "\#" + the next (up to) six units
                    int count = 0;
                    m_currentColorCode = Unicode::String();
                    m_currentColorCode.push_back('\\');                                   // string
                    m_currentColorCode.push_back('#');
                    do
                    {
                        m_currentColorCode.push_back(at(m_iter));
                        ++m_iter;
                        ++m_rawIndex;
                        ++count;
                    } while (count != 6 && m_iter != end);
                }
            }
        }
        else if (escape == '>')
        {
            // \>xxx : indentation
            ++m_iter;
            ++m_rawIndex;
            int count = 0;
            do
            {
                if (m_iter == end)
                    break;
                ++m_iter;
                ++m_rawIndex;
                ++count;
            } while (count != 3);
        }
        else if (escape == '@')
        {
            // \@xx : tab
            ++m_iter;
            ++m_rawIndex;
            int count = 0;
            do
            {
                if (m_iter == end)
                    break;
                ++m_iter;
                ++m_rawIndex;
                ++count;
            } while (count != 2);
        }
    }
}

Unicode::String TextIterator::getPrintableText()
{
    Unicode::String result;

    m_iter = 0;
    m_rawIndex = 0;
    while (m_iter != m_rawText.size())
    {
        skipUnPrintable();
        if (m_iter != m_rawText.size())
        {
            result.push_back(m_rawText[m_iter]);
            ++m_iter;
            ++m_rawIndex;
        }
    }
    return result;
}

void TextIterator::insertTextAtFirstPrintablePosition(const Unicode::String &text)
{
    m_iter = 0;
    m_rawIndex = 0;
    skipUnPrintable();
    m_rawText.insert(static_cast<size_t>(m_rawIndex), text);
}

void TextIterator::insertTextAtPrintablePosition(int position, const Unicode::String &text)
{
    m_iter = 0;
    m_rawIndex = 0;
    if (position >= 0 && position < static_cast<int>(m_rawText.size()))
    {
        skipUnPrintable();
        int index = 0;
        if (position != 0)
        {
            do
            {
                if (m_iter == m_rawText.size())
                    break;
                ++m_iter;
                ++m_rawIndex;
                ++index;
                skipUnPrintable();
            } while (index != position);
        }
        if (m_iter != m_rawText.size())
            m_rawText.insert(static_cast<size_t>(m_rawIndex), text);
    }
}

void TextIterator::insertCurrentColorCodeAtPrintablePosition(int position)
{
    m_iter = 0;
    m_rawIndex = 0;
    if (position >= 0 && position < static_cast<int>(m_rawText.size()))
    {
        skipUnPrintable();
        int index = 0;
        if (position != 0)
        {
            do
            {
                if (m_iter == m_rawText.size())
                    break;
                ++m_iter;
                ++m_rawIndex;
                ++index;
                skipUnPrintable();
            } while (index != position);
        }
        if (m_iter != m_rawText.size())
            m_rawText.insert(static_cast<size_t>(m_rawIndex), m_currentColorCode);
    }
}

void TextIterator::appendText(const Unicode::String &text)
{
    m_rawText += text;
}
