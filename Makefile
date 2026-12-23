# Karaoke Party U. Needs devkitPro (devkitPPC, wut and the Wii U and PPC portlibs).
# SPDX-License-Identifier: GPL-2.0-or-later
include $(DEVKITPRO)/wut/share/wut_rules
.DEFAULT_GOAL := all
.PHONY: all check package
all: out/karaoke-party-u.wuhb

LIBS := -lmpg123 -lSDL2_image -lSDL2_ttf -lSDL2 -ljpeg -lpng -lwebp -lsharpyuv -lfreetype \
        -lharfbuzz -lbz2 -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lbrotlidec -lbrotlicommon \
        -lwut -lstdc++ -lm

out/karaoke-party-u.elf: $(wildcard source/*.c source/*.cpp source/*.h) Makefile
	mkdir -p out
	$(CC) $(MACHDEP) $(RPXSPECS) -O2 -Wall -I$(WUT_ROOT)/include -I$(DEVKITPRO)/portlibs/ppc/include \
	  -I$(DEVKITPRO)/portlibs/wiiu/include/SDL2 -I$(DEVKITPRO)/portlibs/wiiu/include -DCURL_STATICLIB \
	  source/*.c source/accounts.cpp -L$(DEVKITPRO)/portlibs/ppc/lib -L$(WUT_ROOT)/lib \
	  -Wl,--start-group -L$(DEVKITPRO)/portlibs/wiiu/lib $(LIBS) -Wl,--end-group -o $@

out/karaoke-party-u.wuhb: out/karaoke-party-u.elf
	elf2rpl $< out/karaoke-party-u.rpx
	wuhbtool out/karaoke-party-u.rpx $@ "--name=Karaoke Party U" "--short-name=Karaoke Party U" \
	  "--author=Zuppi Games" --icon=assets/branding/icon128.png \
	  --tv-image=assets/branding/tv.png --drc-image=assets/branding/pad.png

check:
	gcc -Wall -Isource tests/tests.c source/gameplay.c source/inputs.c source/party.c source/beat_timer.c \
	  source/pitch.c source/song_parser.c source/scoring.c -lm -o /tmp/check
	cd tests && /tmp/check

package: out/karaoke-party-u.wuhb
	python3 tools/package.py
