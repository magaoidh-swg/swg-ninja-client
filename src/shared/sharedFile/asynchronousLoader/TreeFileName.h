// TreeFileName.h -- the file name normalisation of the original TreeFile (TreeFile::fixUpFileName), shared by both file libraries.
#ifndef SWG_SHAREDFILE_TREEFILENAME_H
#define SWG_SHAREDFILE_TREEFILENAME_H

namespace TreeFileName
{
    void fixUp(char *output, const char *fileName);
}

#endif
