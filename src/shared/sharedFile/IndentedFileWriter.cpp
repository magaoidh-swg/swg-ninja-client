// IndentedFileWriter.cpp -- see IndentedFileWriter.h.
#include "IndentedFileWriter.h"
#include "Fatal.h"
#include <cstdarg>
#include <cstdlib>

IndentedFileWriter::IndentedFileWriter() : m_indentCount(0), m_file(nullptr) {}

IndentedFileWriter::~IndentedFileWriter()
{
    if (m_file)
    {
        fclose(m_file);
        m_file = nullptr;
    }
}

bool IndentedFileWriter::createFile(const char *filename)
{
    if (m_file)
    {
        Warning("m_file is already set, ignoring createFile() call.");
        return false;
    }
    m_file = fopen(filename, "w");
    return m_file != nullptr;
}

IndentedFileWriter *IndentedFileWriter::createWriter(const char *filename)
{
    IndentedFileWriter *writer = new IndentedFileWriter;
    if (writer->createFile(filename))
        return writer;
    delete writer;
    return nullptr;
}

void IndentedFileWriter::indent() { ++m_indentCount; }

void IndentedFileWriter::unindent()
{
    if (m_indentCount < 1)
    {
        Warning("unindent() called when indentation level is [%d], ignoring unindent call.", m_indentCount);
        return;
    }
    --m_indentCount;
}

void IndentedFileWriter::writeLine(const char *line) const
{
    if (!m_file)
        Fatal("writeLine(): m_file is NULL, programmer error.");
    if (!line)
        Fatal("writeLine(): line argument is NULL.");
    for (int i = 0; i < m_indentCount; ++i)
        fputc(9, m_file);
    fputs(line, m_file);
    fputc(10, m_file);
}

void IndentedFileWriter::writeLineFormat(const char *format, ...) const
{
    char buffer[0x800];
    va_list args;
    va_start(args, format);
    _vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    buffer[sizeof(buffer) - 1] = '\0';
    writeLine(buffer);
}
