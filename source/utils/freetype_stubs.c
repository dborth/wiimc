/*
 * devkitPro's FreeType is built with WOFF2 (brotli) and bzip2 support. WiiMC
 * only loads plain TrueType fonts, so these stand in for the bzip2 decoder
 * FreeType calls (libgui stands in for brotli) and keep about 230 KB of them out of MEM1. A WOFF2 or
 * .pcf.bz2 font fails to load instead.
 *
 * Nothing else may use brotli or bzip2: FFmpeg is built without bzlib
 * (CONFIG_BZLIB 0). Remove the stubs if that changes.
 */

#include <bzlib.h>

int BZ2_bzDecompressInit(bz_stream *strm, int verbosity, int small)
{
    return BZ_CONFIG_ERROR;
}

int BZ2_bzDecompress(bz_stream *strm)
{
    return BZ_PARAM_ERROR;
}

int BZ2_bzDecompressEnd(bz_stream *strm)
{
    return BZ_OK;
}
