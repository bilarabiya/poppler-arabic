#!/bin/sh
set -eu

supported=26.12.0
checksum=1c15f3b4ce790e30bc3c4d32d98efb068a4d48701820ea377d257ced083be024
here=$(cd "$(dirname "$0")" && pwd)
library=$HOME/.local/lib/poppler-arabic
bin=$HOME/.local/bin
program=${1:-zathura}

stop() {
	printf '%s\n' "$1" >&2
	exit 1
}

if [ "$program" = undo ]; then
	for file in "$bin"/*; do
		[ -f "$file" ] && [ ! -L "$file" ] || continue
		if [ "$(sed -n 2p "$file" 2>/dev/null | tr -d '\0')" = "library='$library'" ]; then
			rm "$file"
			echo "أزيل $file"
		fi
	done
	rm -f "$library"/libpoppler.so.*
	[ ! -d "$library" ] || rmdir "$library"
	echo "عاد كل شيء كما كان"
	exit 0
fi

case $program in
*/* | -* | '') stop "الاستعمال: ./install.sh [برنامج] أو ./install.sh undo" ;;
esac

for tool in cmake make c++ pkg-config curl patch tar sha256sum pdftotext; do
	command -v "$tool" >/dev/null || stop "ينقصك $tool"
done

installed=$(pdftotext -v 2>&1 | sed -n '1s/.* //p')
[ "$installed" = "$supported" ] || stop "إصدار poppler عندك $installed، وهذه النسخة للإصدار $supported وحده"

target=
old_ifs=$IFS
IFS=:
for dir in $PATH; do
	[ "$dir" != "$bin" ] && [ -x "$dir/$program" ] && target=$dir/$program && break
done
IFS=$old_ifs
[ -n "$target" ] || stop "لا أجد البرنامج $program"

wrapper=$bin/$program
if [ -e "$wrapper" ] || [ -L "$wrapper" ]; then
	[ "$(sed -n 2p "$wrapper" 2>/dev/null | tr -d '\0')" = "library='$library'" ] || stop "الملف $wrapper موجود، ولن أستبدله"
fi

work=$(mktemp -d "${TMPDIR:-/tmp}/poppler-arabic.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' INT TERM

echo "تنزيل poppler $supported"
curl -fsSL -o "$work/poppler.tar.xz" "https://poppler.freedesktop.org/poppler-$supported.tar.xz"
echo "$checksum  $work/poppler.tar.xz" | sha256sum -c - >/dev/null || stop "الملف المنزل ليس كما ينبغي"
tar -xf "$work/poppler.tar.xz" -C "$work"
for file in "$here"/patches/*.patch; do
	patch -s -p1 -d "$work/poppler-$supported" <"$file"
done

echo "البناء، وقد يأخذ دقائق"
cmake -S "$work/poppler-$supported" -B "$work/build" -DCMAKE_BUILD_TYPE=Release -DENABLE_BOOST=OFF -DENABLE_GLIB=OFF -DENABLE_CPP=OFF -DENABLE_QT5=OFF -DENABLE_QT6=OFF -DBUILD_MANUAL_TESTS=OFF -DBUILD_CPP_TESTS=OFF >"$work/log" 2>&1 || { tail -20 "$work/log" >&2; stop "لم يكتمل التجهيز"; }
make -C "$work/build" -j"$(nproc)" poppler >"$work/log" 2>&1 || { tail -20 "$work/log" >&2; stop "لم يكتمل البناء"; }

built=$(basename "$(ls "$work"/build/libpoppler.so.* | grep -E 'so\.[0-9]+$')")
for front in $(ldconfig -p | sed -n 's/.*=> \(.*libpoppler-\(glib\|qt6\|qt5\|cpp\)\.so\.[0-9]*\)$/\1/p'); do
	if LD_LIBRARY_PATH=$work/build ldd -r "$front" 2>&1 | grep -q 'undefined symbol.*poppler'; then
		stop "المكتبة المبنية لا توافق $front"
	fi
done

mkdir -p "$library" "$bin"
install -m 755 -s "$work/build/$built" "$library/new"
mv "$library/new" "$library/$built"

cat >"$work/wrapper" <<EOF
#!/bin/sh
library='$library'
LD_LIBRARY_PATH="\$library\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}" exec '$target' "\$@"
EOF
install -m 755 "$work/wrapper" "$wrapper"

echo "تم. أغلق $program وافتحه من جديد"
case :$PATH: in
*":$bin:"*) ;;
*) echo "أضف $bin إلى PATH ليعمل" ;;
esac
