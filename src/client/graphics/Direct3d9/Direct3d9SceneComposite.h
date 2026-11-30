// Direct3d9SceneComposite.h -- the scene target's composite programs (improvement, no counterpart in the original).  Plugin-internal:
// Direct3d9SceneTarget.cpp calls it inside a composite.
//
// The separable filters of Mitchell and Netravali ("Reconstruction Filters in Computer Graphics", SIGGRAPH '88: the cubic with
// B = 0, C = 1/2 for renderScaleFilter=bicubic, the triangle for bilinear; the box for the tests' supersampled reference) as two passes of one oversized
// triangle each: x from the scene into an intermediate of the back buffer's width and the scene's height (16-bit float, so the cubic's overshoot is kept
// between the passes), then y into the destination.  The programs are checked-in bytecode (Direct3d9SceneCompositeShaders.h, made by fxc from
// Direct3d9SceneComposite.hlsl): no compile at run time.  Every device state a pass sets is named in the Touched it fills, for the scene target's
// handBack.  No code from any other project.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_SCENECOMPOSITE_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_SCENECOMPOSITE_H

#include "Direct3d9SceneTarget.h"

#include <d3d9.h>
#include <string>

namespace Direct3d9
{
    namespace Scene
    {
        namespace Composite
        {
            // texels per output pixel of one pass: 2 ceil(radius footprint) + 2, footprint = max(1, ratio); radius 0.5 box, 1 triangle,
            // 2 cubic
            unsigned taps(Filter filter, double ratio);
            // the kernel: d = distance in source texels / footprint
            double kernelWeight(Filter filter, double d);

            // At the scene target's create (install and after every Reset): the programs once per device (vs_3_0 and ps_3_0 asked from GetDeviceCaps,
            // not the plugin's caps copy; kept over Resets), the vertex declaration, and the intermediate when the scene's size is not the back
            // buffer's.  false: no programs on this device (the composite uses StretchRect).  `why` says what was made or missing, for the log line.
            bool create(const Geometry &geometry, Filter filter, std::string &why);
            void release();                             // the DEFAULT objects (the intermediate): before every Reset
            void remove();                              // the programs and the declaration: removeDevice
            bool programsReady();
            bool intermediateIsFloat();
            IDirect3DTexture9 *intermediate();

            // The separable filter: `source` (sw x sh) into `destination` (dw x dh) through the intermediate (dw x sh).  false (nothing drawn) when no
            // program for the taps exists or the intermediate is missing.  The states set are added to `touched`.
            bool filter(IDirect3DTexture9 *source, unsigned sw, unsigned sh, IDirect3DSurface9 *destination, unsigned dw, unsigned dh, Filter filter,
                        bool shift, Touched &touched);
            // The 1:1 copy program: `source` into `destination` of the same size.  false when there is no program.
            bool copy(IDirect3DTexture9 *source, unsigned w, unsigned h, IDirect3DSurface9 *destination, Touched &touched);

            // the counters of the test export
            struct Counters
            {
                unsigned filterComposites = 0, copyComposites = 0, passes = 0;
                unsigned tapsX = 0, tapsY = 0;          // of the last filter
            };
            const Counters &counters();
            void resetCounters();
        }
    }
}

#endif
