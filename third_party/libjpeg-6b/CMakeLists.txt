# swg_libjpeg6b -- the Independent JPEG Group's libjpeg 6b (27-Mar-1998), the JPEG encoder that the original s207_r.dll (Direct3d9) links
# statically (screenShot, GSSF_jpg; JPEG_LIB_VERSION 62 and sizeof(jpeg_compress_struct) 0x168 are what the plugin passes to jpeg_CreateCompress).
# Unmodified IJG sources: see PROVENANCE.md (origin, checksum, the exact file set and configuration) and README (the licence).
#
# Only the files of the original's link set are built: the compression side (jc*.c, jfdct*.c), the common code (jerror.c, jcomapi.c, jutils.c),
# the memory manager (jmemmgr.c + jmemnobs.c: the original's jpeg_mem_init returns 0, i.e. "no backing store") and the stdio destination
# (jdatadst.c).  The decompression side and jctrans.c are not in the plugin and are not vendored.
#
# Third-party code: compiled with the toolchain's default warning level, not the project's /W4.
enable_language(C)

add_library(swg_libjpeg6b STATIC
    jcapimin.c jcapistd.c jccoefct.c jccolor.c jcdctmgr.c jchuff.c jcinit.c jcmainct.c jcmarker.c jcmaster.c jcomapi.c
    jcparam.c jcphuff.c jcprepct.c jcsample.c jdatadst.c jerror.c jfdctflt.c jfdctfst.c jfdctint.c jmemmgr.c jmemnobs.c jutils.c)
target_include_directories(swg_libjpeg6b PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(swg_libjpeg6b PRIVATE _CRT_SECURE_NO_WARNINGS)
set_target_properties(swg_libjpeg6b PROPERTIES C_STANDARD 90 C_EXTENSIONS ON FOLDER third_party)
