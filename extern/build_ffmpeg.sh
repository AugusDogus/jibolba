#!/bin/sh
# build_ffmpeg.sh CONFIGURE_OPTION...: builds what the game's movies need of FFmpeg, in the folder of its sources, into ./built. For movies.cmake.
# LGPL 2.1 or later: no part under the GPL is switched on. No assembler code, so that every system has the same pictures; no threads, the game has one.
set -e
mkdir build
cd build
../configure --prefix=../built --disable-everything --enable-decoder=bink,binkaudio_dct,binkaudio_rdft --disable-autodetect --disable-programs --disable-doc \
    --disable-avdevice --disable-avformat --disable-avfilter --disable-swscale --disable-swresample --disable-network \
    --disable-pthreads --disable-w32threads --disable-asm --disable-debug --disable-stripping --enable-shared --disable-static --install-name-dir=@rpath "$@"
# zig links with an old glibc, which has sysctl, and compiles with the headers of a new one, which do not. On Linux FFmpeg needs it for nothing.
case " $* " in *" --target-os=linux "*) sed 's/^#define HAVE_SYSCTL 1/#define HAVE_SYSCTL 0/' config.h > config.new && mv config.new config.h;; esac
make -j6 install-libs install-headers
cd ..
rm -r build
