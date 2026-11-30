// UIUtils.h -- typed string <-> value conversions of the UI property system (UIColor "#RRGGBB", UIPoint "x,y", UIRect "l,t,r,b", ...).
#ifndef SWG_CLIENT_UI_UIUTILS_H
#define SWG_CLIENT_UI_UIUTILS_H

#include "UIString.h"
#include "UITypes.h"

#include <vector>

class UIBaseObject;

namespace UIUtils
{
    typedef std::vector<long> LongList;

    // Layout enumeration of UIStyle (UIStyle::L_horizontal = 0, L_vertical = 1; ParseLayout stores 0 / 1).
    enum Layout { L_horizontal = 0, L_vertical = 1 };

    // the helper the canvas calls: intersects `rect` with (left, top, right, bottom); false (rect untouched) when the two do not overlap.
    bool ClipRect(UIRect &rect, UIScalar left, UIScalar top, UIScalar right, UIScalar bottom);
    inline bool ClipRect(UIRect &rect, const UIRect &clip) { return ClipRect(rect, clip.left, clip.top, clip.right, clip.bottom); }

    bool ParseBoolean(const UIString &, bool &);
    bool ParseLong(const UIString &, long &);
    bool ParseInteger(const UIString &, int &);
    bool ParseFloat(const UIString &, float &);
    bool ParseFloatPoint(const UIString &, UIFloatPoint &);
    bool ParsePoint(const UIString &, UIPoint &);
    bool ParseRect(const UIString &, UIRect &);
    bool ParseColor(const UIString &, UIColor &);        // "#RRGGBB", alpha forced to 0xff
    bool ParseColorARGB(const UIString &, UIColor &);    // "#AARRGGBB"
    bool ParseLayout(const UIString &, Layout &);
    int  ParseLongVector(const UIString &, LongList &);
    int  ParseTwoTokens(const UIString &, UIString tokens[2]);

    bool FormatBoolean(UIString &, bool);
    bool FormatLong(UIString &, long);
    bool FormatInteger(UIString &, int);
    bool FormatFloat(UIString &, float);                 // "%0.2f"
    bool FormatPoint(UIString &, const UIPoint &);       // "%d,%d"
    bool FormatFloatPoint(UIString &, const UIFloatPoint &);   // "%0.2f,%0.2f"
    bool FormatRect(UIString &, const UIRect &);         // "%d,%d,%d,%d"
    bool FormatColor(UIString &, const UIColor &);       // "#%02X%02X%02X"
    bool FormatColorARGB(UIString &, const UIColor &);   // "#%02x%02X%02X%02X" (alpha in lower-case hex, as in the original)
    bool FormatLayout(UIString &, Layout);
    bool FormatLongList(UIString &, const LongList &);   // "%d " per element, 1024 byte buffer

    bool FormatBoolean(UINarrowString &, bool);
    bool FormatFloat(UINarrowString &, float);
    bool FormatColor(UINarrowString &, const UIColor &);
    bool FormatColorARGB(UINarrowString &, const UIColor &);
    bool FormatLayout(UINarrowString &, Layout);

    // Narrow-string conveniences used throughout the original (wrap the wide parsers).
    inline bool ParseBoolean(const UINarrowString &s, bool &v) { return ParseBoolean(UIUnicode::narrowToWide(s), v); }
    inline bool ParseLong(const UINarrowString &s, long &v) { return ParseLong(UIUnicode::narrowToWide(s), v); }
    inline bool ParseFloat(const UINarrowString &s, float &v) { return ParseFloat(UIUnicode::narrowToWide(s), v); }
    inline bool ParsePoint(const UINarrowString &s, UIPoint &v) { return ParsePoint(UIUnicode::narrowToWide(s), v); }
    inline bool ParseRect(const UINarrowString &s, UIRect &v) { return ParseRect(UIUnicode::narrowToWide(s), v); }
    inline bool ParseColor(const UINarrowString &s, UIColor &v) { return ParseColor(UIUnicode::narrowToWide(s), v); }

    // Word movement of the text widgets (separators ".\\/!@#$%^&*()-+=|'\"?><{}[]" and whitespace).
    bool MovePointLeftOneWord(const UIString &str, int startpos, int &newpos);
    bool MovePointRightOneWord(const UIString &str, int startpos, int &newpos);

    // Palette colours: ParseColorOrPalette first tries ParseColor, then FindPaletteColor: the lookup registered with SetPaletteLookup when there
    // is one (key = the string), else the default UIPalette's colour of that name.
    typedef bool (*PaletteLookup)(const UINarrowString &name, UIColor &out);
    void SetPaletteLookup(PaletteLookup lookup);
    bool ParseColorOrPalette(const UIString &, UIColor &);
    bool FindPaletteColor(const UINarrowString &name, UIColor &out);   // the registered lookup, else the default palette (false when neither knows the name)

    // Diagnostic dump: writes "Error: '<path>':<message>" and optionally the object's properties to the UI output stream.
    void RunTimeDiagnosticDump(const UIBaseObject *dumpingObject, const char *message, const UIBaseObject *contextObject = nullptr);

    // 32-bit wrapping atoi/atol as in the client's static CRT: no saturation on overflow.
    int CrtAtoi(const char *s);
    double CrtAtof(const char *s);   // value returned in st0 as a double

    // New code, no original counterpart ([ClientImprovements] smoothPlay): the property strings' conversions remember their answers.  The
    // UI copies and links its widgets through their properties as strings (UIBaseObject::CopyPropertiesFrom, Link): every GetProperty
    // formats a value (FormatFloat's "%0.2f" as the 2005 CRT prints it, the "%d" / "#%02X%02X%02X" formats) and every SetProperty parses it again, the
    // same few values over and over.  On, FormatFloat / FormatLong / FormatPoint /
    // FormatColor and ParseFloat / ParseLong / ParsePoint / ParseColor answer a value or a string they converted before (on the calling thread) from a
    // small cache of their results: each of them is a pure function of its argument (the value's bits, the string's characters), so a remembered answer is
    // exactly the one the conversion gives, the failure of a parse (and the untouched output) included.  Off (the default): every call converts, as in the original.
    void SetFastConversions(bool enabled);
    bool GetFastConversions();
}

#endif
