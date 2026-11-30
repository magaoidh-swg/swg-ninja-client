// TextManager.cpp -- see TextManager.h.
#include "TextManager.h"

#include "DataTable.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "TextIterator.h"
#include "UnicodeUtils.h"
#include "utf8.h"

#include <cstdlib>
#include <map>

namespace
{
    typedef std::map<Unicode::String, bool> CussWords;                  // word -> allow sub-string match

    CussWords s_cussWords;
    bool s_installed = false;
    TextManager::RandomSource s_randomSource = nullptr;

    void removeAtExit() { TextManager::remove(); }

    int nextRandom() { return s_randomSource ? s_randomSource() : std::rand(); }

    // unit <= 255 and the CRT isalpha of the "C" locale
    bool isAlpha(Unicode::unicode_char_t c) { return c <= 255 && ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')); }

    // rand % 7
    Unicode::unicode_char_t getFilterLetter()
    {
        switch (nextRandom() % 7)
        {
        case 2: return '#';
        case 3: return '$';
        case 4: return '%';
        case 5: return '&';
        case 6: return '*';
        default: return '@';                                            // cases 0, 1 and the negative results of a negative rand
        }
    }

    bool isExactMatch(const Unicode::String &text)
    {
        return s_cussWords.find(Unicode::toLower(text)) != s_cussWords.end();
    }

    void getAppropriateWord(Unicode::String &text)
    {
        if (isExactMatch(text))
        {
            // an exact word match: plug the whole word with symbols
            for (size_t i = 0; i < text.size(); ++i)
                text[i] = getFilterLetter();
            return;
        }

        // not an exact match: try again with every non-alphabetic unit removed
        Unicode::String alphabetString;
        for (size_t i = 0; i < text.size(); ++i)
            if (isAlpha(text[i]))
                alphabetString.push_back(text[i]);

        if (isExactMatch(alphabetString))
        {
            for (size_t i = 0; i < text.size(); ++i)
                if (isAlpha(text[i]))
                    text[i] = getFilterLetter();
            return;
        }

        // sub-string search for the words that allow it
        const Unicode::String lowerText = Unicode::toLower(text);
        size_t findStartPosition = 0;
        for (;;)
        {
            bool found = false;
            for (CussWords::const_iterator i = s_cussWords.begin(); i != s_cussWords.end(); ++i)
            {
                if (!i->second)
                    continue;
                const Unicode::String &cussWord = i->first;
                if (cussWord.empty())
                    continue;                           // the original would find "" at findStart forever (hang); the shipped table has no empty word
                const size_t index = lowerText.find(cussWord, findStartPosition);
                if (index == Unicode::String::npos)
                    continue;

                for (size_t k = 0; k < cussWord.size(); ++k)
                    text[index + k] = getFilterLetter();
                findStartPosition = index + cussWord.size();
                found = true;
                break;
            }
            if (!found || s_cussWords.empty())
                break;
        }
    }

    void checkText(Unicode::String &text, size_t startIndex, size_t endIndex)
    {
        Unicode::String subString = text.substr(startIndex, endIndex - startIndex);
        getAppropriateWord(subString);
        for (size_t index = 0; index < endIndex - startIndex; ++index)
            text[startIndex + index] = subString[index];
    }
}

void TextManager::setRandomSource(RandomSource source) { s_randomSource = source; }

bool TextManager::isInstalled() { return s_installed; }

int TextManager::getCussWordCount() { return static_cast<int>(s_cussWords.size()); }

void TextManager::install()
{
    Iff iff;
    if (IffSource::open("datatables/chat/profanity_filter.iff", iff, true))
    {
        DataTable dataTable;
        dataTable.load(iff);
        const int rowCount = dataTable.getNumRows();
        s_cussWords.clear();
        for (int index = 0; index < rowCount; ++index)
        {
            const std::string &word = dataTable.getStringValue(0, index);
            const bool allowSubStringMatch = dataTable.getIntValue(1, index) != 0;

            Unicode::UTF16 wordBuf[50];
            Unicode::UTF8_convertToUTF16(word.c_str(), wordBuf, 50);
            Unicode::String unicodeWord;
            for (const Unicode::UTF16 *p = wordBuf; *p; ++p)
                unicodeWord.push_back(*p);
            s_cussWords.insert(std::make_pair(Unicode::toLower(unicodeWord), allowSubStringMatch));
        }
    }
    ExitChain::add(removeAtExit, "TextManager::remove", 0, false);
    s_installed = true;
}

void TextManager::remove()
{
    s_cussWords.clear();
    s_installed = false;
}

Unicode::String TextManager::filterText(const Unicode::String &text)
{
    Unicode::String result(text);

    // pass 1: runs of alphabetic units
    {
        size_t startIndex = Unicode::String::npos;
        size_t currentIndex = 0;
        for (Unicode::String::const_iterator it = text.begin(); it != text.end(); ++it, ++currentIndex)
        {
            const Unicode::unicode_char_t c = *it;
            if (startIndex == Unicode::String::npos)
            {
                if (isAlpha(c))
                    startIndex = currentIndex;
            }
            else if (!isAlpha(c))
            {
                checkText(result, startIndex, currentIndex);
                startIndex = Unicode::String::npos;
            }
        }
        if (startIndex != Unicode::String::npos)
            checkText(result, startIndex, currentIndex);
    }

    // pass 2: runs between spaces
    {
        size_t startIndex = Unicode::String::npos;
        size_t currentIndex = 0;
        for (Unicode::String::const_iterator it = text.begin(); it != text.end(); ++it, ++currentIndex)
        {
            const Unicode::unicode_char_t c = *it;
            if (startIndex == Unicode::String::npos)
            {
                if (c != ' ')
                    startIndex = currentIndex;
            }
            else if (c == ' ')
            {
                checkText(result, startIndex, currentIndex);
                startIndex = Unicode::String::npos;
            }
        }
        if (startIndex != Unicode::String::npos)
            checkText(result, startIndex, currentIndex);
    }
    return result;
}

bool TextManager::isAppropriateText(const Unicode::String &text)
{
    bool result = false;
    const Unicode::String filteredText = filterText(text);
    if (filteredText == text)
    {
        result = true;
        TextIterator textIterator(filteredText);
        const Unicode::String colorCodeRemovedText = textIterator.getPrintableText();
        if (filteredText.size() != colorCodeRemovedText.size())
        {
            const Unicode::String colorCodeRemovedFilteredText = filterText(colorCodeRemovedText);
            if (colorCodeRemovedText != colorCodeRemovedFilteredText)
                result = false;
        }
    }
    return result;
}
