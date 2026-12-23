# The Linux sender. make -C linux; the Mac's is in mac/, Windows' in windows/.
CC      ?= cc
CFLAGS  ?= -O2 -g
WERROR  ?= -Werror   # distribution builds: make WERROR= (newer compilers add warnings)
COMMON  := ../eta-protocol/common
# ETA's own flags stay apart from CFLAGS, so `make CFLAGS=...` (Gentoo, distro builds) only adds optimisation flags
ETA_FLAGS := -std=c11 -Wall -Wextra $(WERROR) -D_GNU_SOURCE -I$(COMMON)

SEND_SRC := eta-send/main.c eta-send/net_tx.c eta-send/net_tx_udp.c $(COMMON)/eta_conf.c \
            $(COMMON)/eta_proto.c $(COMMON)/eta_timeline.c $(COMMON)/eta_clock.c $(COMMON)/eta_testsignal.c $(COMMON)/eta_format.c
SEND_LINUX := eta-send/source_aloop.c eta-send/status.c eta-send/player.c $(COMMON)/eta_decode.c $(COMMON)/eta_flac.c

all: eta-send/eta-send

eta-send/eta-send: $(SEND_SRC) $(SEND_LINUX) $(wildcard eta-send/*.h) $(wildcard $(COMMON)/*.h)
	$(CC) $(CFLAGS) $(ETA_FLAGS) $(SEND_SRC) $(SEND_LINUX) -o $@ -lm -lasound -lpthread

# ETA's tests/ci_loopback.sh "rate": --driver with a pretend sound device
eta-send/eta-send-stub: eta-send/eta-send ../tests/stub_drv.c
	$(CC) $(CFLAGS) $(ETA_FLAGS) $(SEND_SRC) ../tests/stub_drv.c $(filter-out eta-send/source_aloop.c,$(SEND_LINUX)) -o $@ -lm -lpthread

# macOS: the same sender over BPF (M0 test a). make -C linux eta-send-mac; run with sudo.
eta-send-mac: $(subst net_tx.c,net_tx_bpf.c,$(SEND_SRC)) eta-send/net_tx.h
	$(CC) -O2 -std=c11 -Wall -Wextra -Werror -I$(COMMON) $(subst net_tx.c,net_tx_bpf.c,$(SEND_SRC)) -o eta-send/eta-send-mac

test:
	sh ../tests/run.sh

# DESTDIR stages it elsewhere. Off until enabled: systemctl enable --now eta-send
install: all
	install -D -m 0755 eta-send/eta-send $(DESTDIR)/usr/bin/eta-send
	install -D -m 0644 eta-send/eta-send.service $(DESTDIR)/usr/lib/systemd/system/eta-send.service
	install -D -m 0644 eta-send/eta-modprobe.conf $(DESTDIR)/usr/lib/modprobe.d/eta.conf
	install -D -m 0644 eta-send/50-eta.alsa.conf $(DESTDIR)/etc/alsa/conf.d/50-eta.conf
	install -D -m 0644 eta-send/50-eta.wireplumber.conf $(DESTDIR)/usr/share/wireplumber/wireplumber.conf.d/50-eta.conf
	install -D -m 0644 eta-send/eta-send.default $(DESTDIR)/usr/share/eta/eta-send.default
	install -D -m 0644 ../man/eta-send.1 $(DESTDIR)/usr/share/man/man1/eta-send.1
	[ -n "$(DESTDIR)" ] || ! command -v systemctl >/dev/null || systemctl daemon-reload

clean:
	rm -f eta-send/eta-send eta-send/eta-send-stub eta-send/eta-send-mac

.PHONY: all test install clean eta-send-mac
