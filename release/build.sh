#!/bin/sh
set -e
version=26.12.0-2
export DEBIAN_FRONTEND=noninteractive SOURCE_DATE_EPOCH=1767225600 LC_ALL=C.UTF-8
apt-get update -qq
apt-get install -y -qq --no-install-recommends g++ cmake make nasm pkg-config python3 libglib2.0-dev libglib2.0-dev-bin libcairo2-dev libfreetype-dev libfontconfig-dev libpng-dev libnss3-dev zlib1g-dev ca-certificates curl xz-utils patch >/dev/null
work=$(mktemp -d)
cd "$work"
get() {
	curl -fsSLo "$1.tar" "$3"
	echo "$2  $1.tar" | sha256sum -c - >/dev/null
	mkdir "$1"
	tar xf "$1.tar" -C "$1" --strip-components=1
}
get poppler 1c15f3b4ce790e30bc3c4d32d98efb068a4d48701820ea377d257ced083be024 https://poppler.freedesktop.org/poppler-26.12.0.tar.xz
get lcms 18ff5504fa9cc8a2b1f3591180d90ead16c8a2ea78e530523b46eab70e1ca6b9 https://github.com/mm2/Little-CMS/releases/download/lcms2.20/lcms2-2.20.tar.gz
get openjpeg a695fbe19c0165f295a8531b1e4e855cd94d0875d2f88ec4b61080677e27188a https://github.com/uclouvain/openjpeg/archive/refs/tags/v2.5.4.tar.gz
get jpeg 6d47c2b56790451c118a7a5d6a905c7a0f0ca51ba7adeaf5321f576d95ed385a https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/3.2.2/libjpeg-turbo-3.2.2.tar.gz
get brotli 98d35d11a78dc453aebb7d10c3748f3f73ff78c8267c0dc697b8631f67bf7e8f https://github.com/google/brotli/archive/refs/tags/v1.2.1.tar.gz
for file in /src/patches/*.patch; do
	patch -s -p1 -d poppler <"$file"
done
sed -i '/VISIBILITY_PRESET hidden/d; /VISIBILITY_INLINES_HIDDEN/d' poppler/CMakeLists.txt

flags="-O2 -fstack-protector-strong -D_FORTIFY_SOURCE=2 -ffunction-sections -fdata-sections -ffile-prefix-map=$work=."
libs=/usr/lib/x86_64-linux-gnu
(cd lcms && ./configure --quiet --disable-shared --enable-static --with-pic --prefix=/usr --libdir=$libs CFLAGS="$flags" && make -s -j"$(nproc)" -C src && make -s -C src install && make -s -C include install) >/dev/null
for name in openjpeg jpeg brotli; do
	cmake -S $name -B $name/build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DENABLE_SHARED=OFF -DBUILD_CODEC=OFF -DWITH_TURBOJPEG=OFF -DWITH_TOOLS=OFF -DWITH_TESTS=OFF -DBROTLI_DISABLE_TESTS=ON -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_C_FLAGS="$flags" -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_LIBDIR=lib/x86_64-linux-gnu >/dev/null 2>&1
	make -s -j"$(nproc)" -C $name/build >/dev/null
	make -s -C $name/build install >/dev/null
done
cmake -S poppler -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS="$flags" -DCMAKE_C_FLAGS="$flags" -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=OFF -DENABLE_BOOST=OFF -DENABLE_UTILS=OFF -DENABLE_CPP=OFF -DENABLE_QT5=OFF -DENABLE_QT6=OFF -DENABLE_GOBJECT_INTROSPECTION=OFF -DENABLE_LIBCURL=OFF -DENABLE_LIBTIFF=OFF -DENABLE_GPGME=OFF -DENABLE_HARFBUZZ=OFF -DBUILD_GTK_TESTS=OFF -DBUILD_MANUAL_TESTS=OFF -DBUILD_CPP_TESTS=OFF >configured 2>&1 || { tail -20 configured; exit 1; }
make -j"$(nproc)" -C build poppler poppler-glib >made 2>&1 || { grep -A5 error made | head -40; exit 1; }
echo '{ global: poppler_*; local: *; };' >public.ver
out=$work/poppler-arabic
mkdir -p "$out/licenses"
c++ -shared -o "$out/libpoppler-glib.so.8" -s -static-libstdc++ -static-libgcc \
	-Wl,-soname,libpoppler-glib.so.8 -Wl,--version-script=public.ver -Wl,--gc-sections -Wl,-z,relro,-z,now -Wl,--as-needed -Wl,--no-undefined \
	-Wl,--whole-archive build/glib/libpoppler-glib.a -Wl,--no-whole-archive build/libpoppler.a \
	$libs/liblcms2.a $libs/libopenjp2.a $libs/libjpeg.a $libs/libbrotlidec.a $libs/libbrotlicommon.a \
	-lgio-2.0 -lgobject-2.0 -lglib-2.0 -lcairo -lfontconfig -lfreetype -lpng16 -lsmime3 -lnss3 -lplc4 -lnspr4 -lz -lm
cp /out/libokular-arabic.so "$out/"
cp poppler/COPYING "$out/licenses/poppler.txt"
cp lcms/LICENSE "$out/licenses/lcms2.txt"
cp openjpeg/LICENSE "$out/licenses/openjpeg.txt"
cp jpeg/LICENSE.md "$out/licenses/libjpeg-turbo.txt"
cp brotli/LICENSE "$out/licenses/brotli.txt"
chmod -R u=rwX,go=rX "$out"
tar --sort=name --mtime=@$SOURCE_DATE_EPOCH --owner=0 --group=0 --numeric-owner -cf - poppler-arabic | gzip -9n >"/out/poppler-arabic-$version-x86_64.tar.gz"
