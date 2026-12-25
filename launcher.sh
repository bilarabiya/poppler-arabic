#!/bin/sh
library='@library@'
program='@program@'
parts='@parts@'
ready=yes
for part in $parts; do
	[ -e "$part" ] || continue
	case $(LC_ALL=C LD_LIBRARY_PATH=$library ldd -r "$part" 2>&1) in
	*'undefined symbol: poppler_'* | *'not found'*) ready= ;;
	*"$library/libpoppler-glib.so.8 ("*) ;;
	*) ready= ;;
	esac
done
if [ "${1:-}" = --poppler-arabic ]; then
	[ -n "$ready" ]
	exit
fi
if [ -n "$ready" ]; then
	LD_LIBRARY_PATH="$library${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" exec "$program" "$@"
fi
text='توقف إصلاح البحث العربي بعد تحديث في النظام. نزل أحدث نسخة من poppler-arabic ليعود'
printf '%s\n' "$text" >&2
command -v notify-send >/dev/null && notify-send "${program##*/}" "$text" 2>/dev/null
exec "$program" "$@"
