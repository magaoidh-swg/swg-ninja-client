// GroundRadarCrtFormat.h -- "%.<n>f" as the MSVC 6 C runtime of prints it (sprintf / _vsnprintf through
// _cfltcvt), for the radar texts: the range label of the radar texture ("%2.0f m"), the range indicator ("%1.0f m") and the
// tooltip distance ("\nDistance: %.2f").
// The 2005 CRT reduces the value to 17 significant digits and rounds HALF UP at the last printed place; the UCRT rounds the exact binary value half to even,
// so for example 2160.5 prints "2161" in the client but "2160" with the UCRT.  Same rule as the "%0.2f" helper of
// src/client/ui/UIUtils.cpp (file local there).
#ifndef SWG_CLIENT_CUIWIDGETS_GROUNDRADAR_GROUNDRADARCRTFORMAT_H
#define SWG_CLIENT_CUIWIDGETS_GROUNDRADAR_GROUNDRADARCRTFORMAT_H

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace GroundRadarCrtFormat
{
    // the text of printf("%<width>.<decimals>f", v) of the 2005 CRT (decimals 0 .. 15)
    inline std::string fixed(double v, int decimals, int width = 0)
    {
        std::string out;
        if (v != v || v - v != 0.0)
        {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%.*f", decimals, v);
            out = buffer;
        }
        else
        {
            const bool neg = std::signbit(v);
            if (neg)
                v = -v;
            std::string digits;
            int exp10 = 0;
            if (v == 0.0)
                digits = "0";
            else
            {
                char buffer[64];
                std::snprintf(buffer, sizeof(buffer), "%.16e", v);         // d.dddddddddddddddde+XXX: 17 significant digits
                digits.push_back(buffer[0]);
                digits.append(buffer + 2, 16);
                exp10 = std::atoi(buffer + 19);
            }
            std::string intPart;
            std::string frac;
            if (exp10 >= 0)
            {
                while (static_cast<int>(digits.size()) < exp10 + 2 + decimals)
                    digits.push_back('0');
                intPart = digits.substr(0, static_cast<size_t>(exp10) + 1);
                frac = digits.substr(static_cast<size_t>(exp10) + 1);
            }
            else
            {
                intPart = "0";
                frac = std::string(static_cast<size_t>(-exp10 - 1), '0') + digits;
            }
            while (static_cast<int>(frac.size()) < decimals + 1)
                frac.push_back('0');
            const bool up = frac[static_cast<size_t>(decimals)] >= '5';
            std::string all = intPart + frac.substr(0, static_cast<size_t>(decimals));
            if (up)
            {
                int i = static_cast<int>(all.size()) - 1;
                while (i >= 0 && all[static_cast<size_t>(i)] == '9')
                {
                    all[static_cast<size_t>(i)] = '0';
                    --i;
                }
                if (i < 0)
                    all.insert(all.begin(), '1');
                else
                    ++all[static_cast<size_t>(i)];
            }
            out = decimals > 0 ? all.substr(0, all.size() - static_cast<size_t>(decimals)) + "." + all.substr(all.size() - static_cast<size_t>(decimals)) : all;
            if (neg)
                out.insert(out.begin(), '-');
        }
        if (static_cast<int>(out.size()) < width)
            out.insert(out.begin(), static_cast<size_t>(width) - out.size(), ' ');
        return out;
    }
}

#endif
