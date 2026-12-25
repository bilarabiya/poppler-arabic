#!/bin/sh
set -e
export DEBIAN_FRONTEND=noninteractive LC_ALL=C.UTF-8
apt-get update -qq
apt-get install -y -qq --no-install-recommends g++ pkg-config okular-dev libpoppler-qt6-dev qt6-base-dev >/dev/null
g++ -std=c++20 -O2 -fPIC -shared -s -fno-exceptions -fvisibility=hidden -fstack-protector-strong -D_FORTIFY_SOURCE=2 \
	-ffile-prefix-map=/src=. -static-libgcc -Wl,-z,lazy -Wl,-z,relro \
	-I/usr/include/okular -I/usr/include/poppler/qt6 $(pkg-config --cflags Qt6Gui) \
	/src/okular/okular-arabic.cpp -o /out/libokular-arabic.so
