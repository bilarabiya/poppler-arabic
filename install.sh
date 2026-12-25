#!/bin/sh
set -eu

version=26.12.0-3
checksum=5c21c714ed224420c9a0bcdb01eb7e3ac0c24d33bccadad58196da7a6e33179d
file=poppler-arabic-$version-x86_64.tar.gz
link=https://github.com/bilarabiya/poppler-arabic/releases/download/$version/$file
here=$(cd "$(dirname "$0")" && pwd)
library=$HOME/.local/lib/poppler-arabic
bin=$HOME/.local/bin
program=${1:-zathura}

stop() {
	printf '%s\n' "$1" >&2
	exit 1
}

ours() {
	[ -f "$1" ] && [ ! -L "$1" ] && [ "$(sed -n 2p "$1" 2>/dev/null | tr -d '\0')" = "library='$library'" ]
}

if [ "$program" = undo ]; then
	for path in "$bin"/*; do
		if ours "$path"; then
			rm "$path"
			echo "أزيل $path"
		fi
	done
	rm -f "$library"/libpoppler.so.* "$library"/libpoppler-glib.so.8 "$library"/libokular-arabic.so "$library"/licenses/*.txt
	[ ! -d "$library/licenses" ] || rmdir "$library/licenses"
	[ ! -d "$library" ] || rmdir "$library"
	echo "عاد كل شيء كما كان"
	exit 0
fi

case $program in
*/* | -* | '') stop "الاستعمال: ./install.sh [برنامج] أو ./install.sh undo" ;;
esac
[ "$(uname -s) $(uname -m)" = "Linux x86_64" ] || stop "النسخة الجاهزة لأجهزة إنتل و AMD ذات 64 بت، على لينكس"
for tool in curl tar sha256sum ldd; do
	command -v "$tool" >/dev/null || stop "ينقصك $tool"
done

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
	ours "$wrapper" || stop "الملف $wrapper موجود، ولن أستبدله"
fi

folder="*/$program/*"
needs='libpoppler-glib\.so\.8'
part=
if [ "$program" = okular ]; then
	folder='*/qt6/plugins/okular_generators/okularGenerator_poppler.so'
	needs='libpoppler-qt6\.so'
	part=libokular-arabic.so
fi
parts=$({
	echo "$target"
	find /usr/lib /usr/lib64 /usr/libexec -path "$folder" -name '*.so*' -type f 2>/dev/null
} | while read -r path; do
	path=$(readlink -f "$path")
	case $path in *' '*) continue ;; esac
	! grep -q "$needs" "$path" || echo "$path"
done | sort -u)
[ -n "$parts" ] || stop "لا يقرأ $program ملفات PDF بمكتبة poppler-glib أو بنسخة Qt 6 منها، فلا ينفعه هذا الإصلاح"

work=$(mktemp -d "${TMPDIR:-/tmp}/poppler-arabic.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM

if [ -n "${POPPLER_ARABIC_FILE:-}" ]; then
	cp "$POPPLER_ARABIC_FILE" "$work/$file"
else
	curl -fsSL -o "$work/$file" "$link" || stop "تعذر التنزيل"
fi
echo "$checksum  $work/$file" | sha256sum -c - >/dev/null 2>&1 || stop "الملف المنزل ليس كما ينبغي"
tar -xzf "$work/$file" -C "$work"

launcher() {
	awk -v library="$1" -v program="$target" -v part="$part" '
		$0 == "library=\047@library@\047" { print "library=\047" library "\047"; next }
		$0 == "program=\047@program@\047" { print "program=\047" program "\047"; next }
		$0 == "parts=\047@parts@\047" { print "parts=\047" ENVIRON["PARTS"] "\047"; next }
		$0 == "beside=\047@beside@\047" { print "beside=\047" (part ? library "/" part : "") "\047"; next }
		{ print }' "$here/launcher.sh"
}
export PARTS="$parts"
launcher "$work/poppler-arabic" >"$work/try"
sh "$work/try" --poppler-arabic || stop "المكتبة لا توافق $program على هذا النظام، ولم يتغير شيء"

mkdir -p "$library/licenses" "$bin"
install -m 644 "$work"/poppler-arabic/licenses/*.txt "$library/licenses/"
install -m 755 "$work/poppler-arabic/libpoppler-glib.so.8" "$library/new"
mv "$library/new" "$library/libpoppler-glib.so.8"
install -m 755 "$work/poppler-arabic/libokular-arabic.so" "$library/new"
mv "$library/new" "$library/libokular-arabic.so"
rm -f "$library"/libpoppler.so.*
launcher "$library" >"$work/launcher"
install -m 755 "$work/launcher" "$wrapper"

echo "تم. أغلق $program وافتحه من جديد"
case :$PATH: in
*":$bin:"*) ;;
*) echo "أضف $bin إلى PATH ليعمل" ;;
esac
