// ClientDataFileMath.h -- the few arithmetic helpers shared by the ClientDataFile family.
#ifndef SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATAFILEMATH_H
#define SWG_CLIENT_GAME_CLIENTDATAFILE_CLIENTDATAFILEMATH_H

namespace ClientDataFileMath
{
    inline float degreesToRadians(float degrees)
    {
        return static_cast<float>((static_cast<double>(degrees) * static_cast<double>(3.1415927f)) * static_cast<double>(0.0055555557f));
    }
}

#endif
