// AlterResult.h -- the float "alter time" protocol used by Object / Appearance / Controller / Dynamics::alter.
//
#ifndef SWG_SHARED_OBJECT_ALTERRESULT_H
#define SWG_SHARED_OBJECT_ALTERRESULT_H

class AlterResult
{
public:
    static const float cms_keepNoAlter;   // 3.3e38f
    static const float cms_kill;          // 3.4e38f

    // kill wins; otherwise the smaller (earlier) requested alter time wins
    static void incorporateAlterResult(float &accumulator, float newResult);
    static void toString(char *buffer, int bufferSize, float result);
};

#endif
