#!/bin/sh
library='@library@'
program='@program@'
parts='@parts@'
beside='@beside@'
ready=yes
fits() {
	case $(LC_ALL=C LD_LIBRARY_PATH=$library ldd -r "$1" 2>&1) in
	*'undefined symbol: poppler_'* | *'not found'*) ready= ;;
	*"$2"*) ;;
	*) ready= ;;
	esac
}
for part in $parts; do
	[ -e "$part" ] || continue
	if [ -z "$beside" ]; then
		fits "$part" "$library/libpoppler-glib.so.8 ("
	elif ! LC_ALL=C grep -q 'libOkular6Core\.so\.[345]' "$part"; then
		ready=
	fi
done
if [ -n "$beside" ]; then
	[ -e "$beside" ] || ready=
	case $beside in *[\ :]*) ready= ;; esac
	fits "$library/libpoppler-glib.so.8" 'libc.so.6 ('
fi
if [ "${1:-}" = --poppler-arabic ]; then
	[ -n "$ready" ]
	exit
fi
if [ -n "$ready" ] && [ -n "$beside" ]; then
	LD_PRELOAD="$beside${LD_PRELOAD:+:$LD_PRELOAD}" exec "$program" "$@"
elif [ -n "$ready" ]; then
	LD_LIBRARY_PATH="$library${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" exec "$program" "$@"
fi
text='توقف إصلاح البحث العربي بعد تحديث في النظام. نزل أحدث نسخة من poppler-arabic ليعود'
printf '%s\n' "$text" >&2
command -v notify-send >/dev/null && notify-send "${program##*/}" "$text" 2>/dev/null
exec "$program" "$@"
