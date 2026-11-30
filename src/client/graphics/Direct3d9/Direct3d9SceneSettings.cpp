// Direct3d9SceneSettings.cpp -- see Direct3d9SceneSettings.h (improvement, no counterpart in the original).
#include "Direct3d9SceneSettings.h"
#include "HdrDisplay.h"    // HdrRequest (a plain struct; nothing of swg_d3d9_hdr is linked)

#include <cctype>
#include <cstdarg>
#include <string>

namespace Direct3d9
{
    namespace
    {
        const char *const cms_section = "ClientImprovements";

        SceneSettings s_settings;

        // lower case, without the blanks around it
        std::string lower(std::string s)
        {
            for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            const size_t first = s.find_first_not_of(" \t"), last = s.find_last_not_of(" \t");
            return first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
        }

        class Reader
        {
        public:
            explicit Reader(const SceneConfigAccess &access) : m_access(access) {}

            int number(const char *key, int defaultValue) const { return m_access.getKeyInt(cms_section, key, defaultValue); }
            bool flag(const char *key, bool defaultValue) const { return m_access.getKeyBool(cms_section, key, defaultValue); }

            // true when the key is set at all (getKeyBool answers its default for a key that is not set: true / false with the two defaults)
            bool isSet(const char *key) const { return !(flag(key, true) && !flag(key, false)); }

            // the key's word, lower case; empty without a word reader
            std::string word(const char *key, std::string &source) const
            {
                source = "no configuration";
                return m_access.getWord ? lower(m_access.getWord(key, source)) : std::string();
            }

            void report(const char *key, const char *format, ...) const
            {
                if (!m_access.report)
                    return;
                va_list ap;
                va_start(ap, format);
                m_access.report(key, format, ap);
                va_end(ap);
            }

        private:
            const SceneConfigAccess &m_access;
        };

        // hdr, hdrPaperWhite, hdrHighlights, hdrPeak: the three after hdr only with hdr on
        void readHdr(const Reader &in, SceneSettings &s)
        {
            if (in.number("hdr", 0) == 0)
                return;
            s.hdr = true;
            const int paper = in.number("hdrPaperWhite", 0);
            if (paper < 0) in.report("hdrPaperWhite", "%d is not 0 or 80 .. 400 nits: 0 (the Windows SDR white level)", paper);
            else if (paper > 0 && paper < 80) { in.report("hdrPaperWhite", "%d clamped to 80", paper); s.hdrPaperWhite = 80; }
            else if (paper > 400) { in.report("hdrPaperWhite", "%d clamped to 400", paper); s.hdrPaperWhite = 400; }
            else s.hdrPaperWhite = paper;
            s.hdrHighlights = in.number("hdrHighlights", 0) != 0;
            const int peak = in.number("hdrPeak", 0);
            if (peak < 0) in.report("hdrPeak", "%d is not 0 or 80 .. 10000 nits: 0 (DXGI's MaxLuminance)", peak);
            else if (peak > 0 && peak < 80) { in.report("hdrPeak", "%d clamped to 80", peak); s.hdrPeak = 80; }
            else if (peak > 10000) { in.report("hdrPeak", "%d clamped to 10000", peak); s.hdrPeak = 10000; }
            else s.hdrPeak = peak;
            const std::string paperText = s.hdrPaperWhite ? std::to_string(s.hdrPaperWhite) + " nits" : std::string("the Windows SDR white level");
            const std::string peakText = s.hdrPeak ? std::to_string(s.hdrPeak) + " nits" : std::string("DXGI's MaxLuminance");
            in.report("hdr", "on (an HDR swapchain where the monitor is in HDR mode); paper white %s, highlights %s, peak %s", paperText.c_str(),
                      s.hdrHighlights ? "on" : "off", peakText.c_str());
        }

        // renderScale, msaa, shadowSoftness, smaa / aa; then, only when one of them asks for the scene target, renderScaleFilter and (msaa above 1)
        // msaaAlphaToCoverage / msaaCentroid
        void readSceneTarget(const Reader &in, SceneSettings &s)
        {
            const int scale = in.number("renderScale", 100);
            if (scale <= 0) in.report("renderScale", "%d is not a percentage of 50 .. 200: 100 (off)", scale);
            else if (scale < 50) { in.report("renderScale", "%d clamped to 50", scale); s.scalePercent = 50; }
            else if (scale > 200) { in.report("renderScale", "%d clamped to 200", scale); s.scalePercent = 200; }
            else s.scalePercent = scale;

            const int msaa = in.number("msaa", 1);
            s.samples = msaa >= 8 ? 8 : msaa >= 4 ? 4 : msaa >= 2 ? 2 : 1;
            if (msaa != 1 && msaa != 2 && msaa != 4 && msaa != 8) in.report("msaa", "%d is not 1, 2, 4 or 8: %d", msaa, s.samples);

            const int softness = in.number("shadowSoftness", 0);
            s.shadowSoftness = softness < 0 ? 0 : softness > 4 ? 4 : softness;
            if (softness < 0 || softness > 4) in.report("shadowSoftness", "%d is not 0 .. 4: %d", softness, s.shadowSoftness);

            s.smaa = in.number("smaa", 0) != 0;
            if (in.isSet("aa"))   // aa=smaa: a word, so read from the configuration only when the key is set
            {
                std::string source;
                const std::string aa = in.word("aa", source);
                if (aa == "smaa") s.smaa = true;
                else in.report("aa", "'%s' (%s) is not smaa: ignored", aa.c_str(), source.c_str());
            }

            if (s.scalePercent == 100 && s.samples == 1 && !s.smaa && s.shadowSoftness == 0)   // no scene target wanted: nothing more read or logged
                return;

            if (s.samples > 1)
            {
                s.alphaToCoverage = in.flag("msaaAlphaToCoverage", false);
                s.centroidRequested = in.flag("msaaCentroid", false);
                if (s.centroidRequested)
                    in.report("msaaCentroid", "requested, but not available on this renderer (the plugin has no centroid sampling for the game's pixel programs): off");
            }
            std::string source;
            const std::string filter = in.word("renderScaleFilter", source);
            if (filter == "bilinear") s.filter = SceneSettings::Bilinear;
            else if (filter.empty() || filter == "bicubic") s.filter = SceneSettings::Bicubic;
            else in.report("renderScaleFilter", "'%s' (%s) is not bilinear / bicubic: bicubic", filter.c_str(), source.c_str());

            in.report("renderScale", "%d %% (the 3D scene; the UI at the window's resolution), filter %s, msaa %d, alpha to coverage %s, centroid %s, smaa %s",
                      s.scalePercent, sceneFilterName(s.filter), s.samples, s.alphaToCoverage ? "on" : "off",
                      s.centroidRequested ? "unavailable" : "off", s.smaa ? "on" : "off");
            if (s.shadowSoftness > 0)
                in.report("shadowSoftness", "%d window pixels (the stencil shadows' edge, soft mask in the scene target)", s.shadowSoftness);
        }
    }

    bool SceneSettings::anyActive() const
    {
        return scalePercent != 100 || samples > 1 || smaa || shadowSoftness > 0 || hdr;
    }

    const SceneSettings &sceneSettings()
    {
        return s_settings;
    }

    Direct3d9Hdr::HdrRequest hdrRequest(const SceneSettings &settings)
    {
        Direct3d9Hdr::HdrRequest request;
        request.on = settings.hdr;
        if (!settings.hdr)
            return request;    // off: no numbers either
        request.paperWhite = settings.hdrPaperWhite;
        request.peak = settings.hdrPeak;
        request.highlights = settings.hdrHighlights;
        return request;
    }

    const char *sceneFilterName(SceneSettings::Filter filter)
    {
        return filter == SceneSettings::Bilinear ? "bilinear" : "bicubic";
    }

    void readSceneSettings(const SceneConfigAccess &access)
    {
        s_settings = SceneSettings();
        if (!access.getKeyBool || !access.getKeyInt)
        {
            s_settings.enabled = false;                          // no way to read [ClientImprovements]: nothing read, no test switch either
            return;
        }
        if (!access.getKeyBool(cms_section, "enabled", true))   // the original's path: no improvement at all, nothing read or logged
        {
            s_settings.enabled = false;
            return;
        }
        const Reader in(access);
        SceneSettings s;
        readHdr(in, s);           // first: hdr's line comes before the scene target's
        readSceneTarget(in, s);
        s_settings = s;
    }
}
