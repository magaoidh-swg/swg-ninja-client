// IndentedFileWriter.h -- text file writer with a tab indentation level.
#ifndef SWG_SHAREDFILE_INDENTEDFILEWRITER_H
#define SWG_SHAREDFILE_INDENTEDFILEWRITER_H

#include <cstdio>

class IndentedFileWriter
{
public:
    static IndentedFileWriter *createWriter(const char *filename);
    ~IndentedFileWriter();
    void indent();
    void unindent();
    void writeLine(const char *line) const;
    void writeLineFormat(const char *format, ...) const;
    int  getIndentCount() const { return m_indentCount; }
private:
    IndentedFileWriter();
    bool createFile(const char *filename);
    int   m_indentCount;
    FILE *m_file;
};

#endif
