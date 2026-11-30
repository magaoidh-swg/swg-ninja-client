// SetupSharedImage.cpp -- see SetupSharedImage.h.
#include "SetupSharedImage.h"

#include "ConfigFile.h"
#include "ExitChain.h"
#include "ImageFormatList.h"
#include "ImageManipulation.h"
#include "InstallTimer.h"
#include "TargaFormat.h"

namespace
{
    bool ms_installed;
    bool ms_sample;
    TargaFormat *ms_targaFormat;
}

void SetupSharedImage::install(const ConfigFile *config, const Data &data)
{
    InstallTimer const installTimer("SetupSharedImage::install");

    ms_sample = config ? config->getKeyBool("SharedImage", "sample", 0, false) : false;
    ImageFormatList::install();
    ImageManipulation::install(ImageManipulation::Data());
    ms_installed = true;
    ExitChain::add(SetupSharedImage::remove, "SetupSharedImage", 0, false);

    if (data.installTargaFormat)
    {
        ms_targaFormat = new TargaFormat();
        ImageFormatList::addImageFormat(ms_targaFormat);
    }
}

void SetupSharedImage::remove()
{
    if (ms_targaFormat)
    {
        ImageFormatList::removeImageFormat(ms_targaFormat);
        delete ms_targaFormat;
    }
    ms_targaFormat = 0;
    ms_installed = false;   // the original leaves set; cleared here so isInstalled (reconstruction accessor) reports the state
}

bool SetupSharedImage::isInstalled() { return ms_installed; }
bool SetupSharedImage::getSample() { return ms_sample; }
