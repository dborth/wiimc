# Vendored libraries

devkitPro doesn't package most of these for the Wii, so WiiMC carries
copies of them here, with the local changes each section lists.
`CMakeLists.txt` builds them before MPlayer and WiiMC: libntfs, libdvm, and
mbedTLS as its own targets, libiconv and FFmpeg with their own build
systems. The
libraries MPlayer and FFmpeg look for go into `external` in the build
folder (headers in `include/`, static libraries in `lib/`), and nothing is
installed into `$DEVKITPRO`.

## libntfs

- Upstream: https://github.com/extremscorner/libntfs
- Version: master, commit `f73a4d1ff9e2d6bd8fdc7c8caa3a74df74803103`
  ("Updated to NTFS-3G 2026.9.28", 2026-09-29)
- Fetched: 2026-10-09 (`git archive` of that commit, no `.git`)
- Licence: GPL version 2 or later (`LICENSE`)

Local patch, so it builds against devkitPro's libogc 3 instead of libogc2:

- `DISC_INTERFACE` hooks are called in devkitPro's form, without the
  interface pointer as first argument.
- Interface pointers are `const DISC_INTERFACE *`, because devkitPro
  declares `__io_wiisd` and `__io_wiidvd` const. This changes the
  prototypes of `ntfsMount`, `ntfsMountDevice` and `ntfsFindPartitions`.
- devkitPro's `DISC_INTERFACE` has no `flush` hook, so `_NTFS_cache_flush`
  and `ntfs_device_gekko_io_sync` stop after writing back dirty pages.
- `source/cache2.c` carries a copy of libogc2's `SYS_IsDMAAddress`, which
  libogc 3 lacks.
- `source/types.h` includes `<gcbool.h>` for `BOOL`, `TRUE` and `FALSE`.
- `source/ea.c` maps `makedev` to libogc 3's `mkdev`.

## libdvm and FatFs

- Upstream: https://github.com/devkitPro/libdvm and
  https://github.com/devkitPro/fatfs-mod (ChaN's FatFs R0.15a with
  devkitPro's changes)
- Version: libdvm 2.1.0 (tag `v2.1.0`, commit
  `3006b93714b2cac7e052dbc44903b3ef29d2965a`) and fatfs-mod 0.15.3 (tag
  `v0.15.3`, commit `6d3e8f89202223bf70e957357dd31405b17d1f95`), the
  sources of devkitPro's `libfat-ogc` 2.1.0-4 package
- SHA-256 of the GitHub tarballs, as that package lists them:
  `f3fc17671c8234b345a8b742252d4f26bbe481d8f73b6f990b0d820e97a0616f`
  (libdvm) and
  `26f55e648df6b5cc05204d9288b0c93d30572872c834c2a861b591bad1a3997f`
  (fatfs-mod)
- Fetched: 2026-11-15
- Licence: libdvm is under the Zope Public License 2.1 (`COPYING`); FatFs
  is under ChaN's own licence, which `fatfs/LICENSE.txt` copies from the
  head of `ff.h`.
- Laid out as the package builds it, with fatfs-mod in `fatfs/`. Trimmed
  to the files a Wii build compiles: the GBA and DS sources
  (`dvm_calico.c`, `dvm_libgba.c`, `nitrofs.c`, and `filesystem.h`),
  FatFs's example `diskio.c` and `ffsystem.c`, its test program, and the
  build files are removed.
- Reads and writes SD cards and USB drives formatted FAT or exFAT.
  `CMakeLists.txt` builds it as `libfat.a` with the package's options for
  the Wii, in place of devkitPro's.

Local changes:

- `fatfs/source/ffconf.h` sets `FF_FS_EXFAT` to 1, which turns on exFAT,
  and `FF_USE_FASTSEEK` to 1. `source/fat_driver.c` gives a file opened
  to read and at least 1 MiB in size a map of its fragments, so seeking
  back in it no longer follows its cluster chain from the start.
- `source/fat_driver.c` defines `fatGetVolumeLabel`, which `fat.h`
  declares. It gives the label in UTF-8, in up to 34 bytes.
- Two fixes from libdvm's master after 2.1.0 (commits `4416c7af` and
  `aa0b5aa7`): `FAT_setAttr` passes the attribute and mask to `f_chmod`
  the right way round, and the partition prober reads its numbers with
  `_dvmRead32`.

## libiconv

- Upstream: https://ftp.gnu.org/gnu/libiconv/
- Version: GNU libiconv 1.19 (`libiconv-1.19.tar.gz`, signature checked
  against the GNU keyring, signed by Bruno Haible)
- SHA-256 of the tarball:
  `88dd96a8c0464eca144fc791ae60cd31cd8ee78321e67397e25fc095c4a19aa6`
- Fetched: 2026-10-09
- Licence: the library (`lib/`, `libcharset/`, `include/`) is LGPL 2.1 or
  later (`COPYING.LIB`); the `iconv` program is GPL 3 or later (`COPYING`).
- Trimmed to the library: the `iconv` program and its gnulib copy
  (`src/`, `srclib/`), tests, translations, man pages, Windows and OS/2
  files and the gnulib import tooling are removed. `configure` still reads
  the `Makefile.in` of each removed directory, so those stay.

Local patch, which keeps about 650 KB of tables out of MEM1:

- `lib/encodings.def` leaves out the converters of the CJK encodings that
  nothing in WiiMC can ask for: EUC-JP, CP932, ISO-2022-JP (and -1, -2,
  -MS), GBK, CP936, GB18030, ISO-2022-CN (and -EXT), HZ, EUC-TW, CP950,
  BIG5-HKSCS, JOHAB, ISO-2022-KR, and the JIS X 0212 and ISO-IR-165
  character sets. The subtitle codepages in WiiMC's settings (Shift_JIS,
  GB2312, Big5 and CP949 among them) and EUC-KR keep theirs.
- `lib/iconv_open1.h` rejects an encoding without converters, so
  `iconv_open` fails with `EINVAL` as it does for an unknown name.
- `lib/loop_unicode.h` no longer transliterates (`//TRANSLIT`). WiiMC
  converts only to UTF-8 and UTF-16, which never need it.

## projectM

- Upstream: https://github.com/projectM-visualizer/projectm
- Version: libprojectM from 2007-2009, ported to the Wii by Rhys "Shareese"
  Koedijk in 2009; in WiiMC since its first commit
- Licence: LGPL 2.1 or later (`LICENSE`)
- A music visualiser that plays MilkDrop presets.

## FriBidi

- Upstream: https://github.com/fribidi/fribidi
- Version: GNU FriBidi 0.19.2; in WiiMC since its first commit
- Licence: LGPL 2.1 or later (`COPYING`)
- Lays out right-to-left text, such as Arabic and Hebrew.

## FFmpeg

- Upstream: https://git.ffmpeg.org/ffmpeg.git
- Version: FFmpeg 9.0.2 (tag `n9.0.2`, commit
  `946fcce07b6dcd0331c8cc609192aeff5e1924f8`)
- Fetched: 2026-11-03
- Licence: LGPL 2.1 or later (`COPYING.LGPLv2.1`, `LICENSE.md`); WiiMC
  builds it with the GPL parts enabled, which makes the result GPL.
- Trimmed to what WiiMC's build reads: the sources and headers its objects
  are compiled from, the build machinery (`configure`, `ffbuild/`, the
  library Makefiles and version scripts), the component lists `configure`
  scans, the libraries' public headers, and the licence and release files.
  1,751 of the 10,424 files remain. A build of the trimmed tree compiles
  to the same code as one of the whole tree.

Local changes:

- `Makefile` includes the Makefiles of `tools/`, `fftools/`, `doc/` and
  `tests/` only if they exist, since the trim removes those directories.
- `libavutil/tx_template.c`: with `FF_TX_SMALL_SR_TABLES` the static
  split-radix tables and their codelets stop at 2^15 points instead of
  2^17. Longer power-of-two transforms use the generic codelets.
- `libavcodec/h264*.c`: with `FF_H264_8BIT_ONLY` the H.264 DSP,
  prediction, IDCT and qpel functions are built for 8-bit video only, and
  the SPS parser turns away a stream of any other bit depth.
- `libavcodec/vp9.c`, `libavcodec/vp9dsp.c`: with `FF_VP9_8_10BIT_ONLY`
  the 12-bit DSP functions aren't referenced, so they aren't linked, and
  the header parser turns away 12-bit streams.
- `libavcodec/hevc/dsp.c`, `libavcodec/hevc/pred.c`, `libavcodec/hevc/ps.c`:
  with `FF_HEVC_8_10BIT_ONLY` the DSP and prediction functions are built
  for 8- and 10-bit video only, and the SPS parser turns away 9- and 12-bit
  streams.
- `libavcodec/vp9.c`: with `FF_VP9_SKIP_LOOP_FILTER` VP9 skips its loop
  filter when `skip_loop_filter` asks for all frames, as H.264, HEVC, and
  VP8 already do.
- `libavutil/tx.c`: with `FF_TX_FLOAT_ONLY` only the float transforms are
  listed, so the double and int32 ones aren't linked, and `av_tx_init()`
  returns `AVERROR(ENOSYS)` for those types.
- `configure`: the PowerPC probe for `dcbzl` only runs when the option is
  still on, so `--disable-dcbzl` takes effect.
- `libavformat/matroskadec.c`, `libavformat/demux.c`: with
  `FF_LEAN_ATTACHMENTS` the Matroska demuxer lets go of its own copy of an
  attachment once the stream holds it, and an attachment stream's internal
  codec context gets no copy.
- `libavcodec/h274.c`, `libswscale/utils.c`: with `FF_HEAP_TABLES` the
  H.274 film grain database is allocated the first time a stream needs it,
  and swscale allocates its XYZ gamma tables as it does with `CONFIG_SMALL`.
- `libavformat/seek.c`: with `FF_INDEX_BUFFER_MAX` the read buffer a badly
  interleaved file asks for stays within that size.
- `libavformat/tls_mbedtls.c`: the parts for listen mode, WHIP and DTLS
  are only built when mbedTLS has the features they need, which WiiMC's
  TLS 1.2 client configuration leaves out.
- `libavformat/network.h`: with `FF_NO_MSG_NOSIGNAL` sends go out without
  `MSG_NOSIGNAL`. libogc defines it, but the Wii's IOS fails any send that
  has it.

## mbedTLS

- Upstream: https://github.com/Mbed-TLS/mbedtls (3.6 LTS branch)
- Version: Mbed TLS 3.6.7 (`mbedtls-3.6.7.tar.bz2` from the GitHub release)
- SHA-256 of the tarball:
  `a7e8bcbec0e6f761b4af24f25677626b35f762f68eef79c08677a363212d11f6`
- Fetched: 2026-11-03
- Licence: Apache 2.0 or GPL 2.0 or later, at the user's choice
  (`LICENSE`); WiiMC takes it under GPL 2.0 or later.
- Trimmed to the library: `include/`, `library/`, `LICENSE` and
  `README.md`.

Local changes:

- `include/mbedtls/mbedtls_config.h` is WiiMC's configuration: a TLS 1.2
  client (ECDHE-RSA, ECDHE-ECDSA and RSA key exchange; AES-GCM, AES-CBC and
  ChaCha20-Poly1305; P-256, P-384, P-521 and X25519; SHA-1 to SHA-512),
  X.509 certificate parsing, PEM, and CA files from SD or USB. Server
  records up to 16 KiB are accepted; the client's own are at most 4 KiB.
- `src/lib/mbedtls-wii/platform_wii.c`, outside the vendored tree and built
  into `libmbedcrypto.a`, supplies the millisecond clock and the entropy
  source for the Wii.
