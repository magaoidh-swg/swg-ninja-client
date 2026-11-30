# libjpeg 6b (Independent JPEG Group)

This directory holds an UNMODIFIED subset of the IJG JPEG library, release 6b of 27-Mar-1998.
Copyright (C) 1991-1998, Thomas G. Lane. The licence is the LEGAL ISSUES section of `README` (kept verbatim): the software
may be redistributed and used for any purpose provided the copyright notice stays and the IJG is credited in documentation.
"This software is based in part on the work of the Independent JPEG Group."

## Why it is here

The original Direct3d9 plugin `s207_r.dll` (and not the exe) contains the JPEG encoder behind `screenShot(GSSF_jpg)`: the screenshot
function calls `jpeg_std_error`, `jpeg_CreateCompress(cinfo, 62, 0x168)`, `jpeg_stdio_dest`, `jpeg_set_defaults`,
`jpeg_set_quality(cinfo, q, TRUE)`, `jpeg_start_compress`, `jpeg_write_scanlines`, `jpeg_finish_compress` and
`jpeg_destroy_compress`. The version argument 62 is `JPEG_LIB_VERSION` of release 6b (6.0 would pass 60). The error
message tables in the DLL are the 6b `jerror.h` texts, the memory manager is `jmemnobs.c` (`jpeg_mem_init` returns 0,
`jpeg_get_small` is `malloc`), and `jinit_memory_mgr` reads the `JPEGMEM` environment variable and uses `MAX_ALLOC_CHUNK`
1000000000, all as in 6b. The library is therefore stock IJG code, so this project includes it as source instead of rewriting it.

## Origin

* Archive: `jpegsrc.v6b.tar.gz` from https://www.ijg.org/files/jpegsrc.v6b.tar.gz (613261 bytes)
* SHA-256: `75c3ec241e9996504fe02a9ed4d12f16b74ade713972f3db9e65ce95cd27e35d`

## Files

Copied unchanged from `jpeg-6b/`: `jcapimin.c jcapistd.c jccoefct.c jccolor.c jcdctmgr.c jchuff.c jcinit.c jcmainct.c jcmarker.c
jcmaster.c jcomapi.c jcparam.c jcphuff.c jcprepct.c jcsample.c jdatadst.c jerror.c jfdctflt.c jfdctfst.c jfdctint.c jmemmgr.c
jmemnobs.c jutils.c`, the headers `jchuff.h jdct.h jerror.h jinclude.h jmemsys.h jmorecfg.h jpegint.h jpeglib.h jversion.h`, and
`README`. `jconfig.h` is the archive's `jconfig.vc` (the Visual C++ configuration), copied under the name the library includes.

Not vendored (not in the plugin): the decompression modules `jd*.c`, `jidct*.c`, `jquant*.c`, the transcoder `jctrans.c`, the other
memory managers, the command line programs.

## Configuration

`jconfig.vc` + the stock `jmorecfg.h`: 8-bit samples, `DCT_ISLOW_SUPPORTED` (default method `JDCT_ISLOW`), progressive and
entropy optimisation supported, arithmetic coding not. The screenshot code never changes the defaults except the quality.
`INT32` is `long` inside the library; C++ translation units that also include `<windows.h>` must `#define XMD_H` before
`jpeglib.h` so that `INT32` comes from the Windows headers (same size on x86).
