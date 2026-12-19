# SPDX-License-Identifier: GPL-2.0-only
#
# Classic out-of-tree kbuild entry point.  The annibale android17-6.18 tree
# is normally built through Bazel/Kleaf, so this Makefile is for a prepared
# kbuild tree (scripts/make with a configured build tree).  No kernel tree
# is ever written by the checks in this workspace:
#   scripts/check_mipps.sh uses the prebuilt clang with -fsyntax-only/-c
#   and keeps every output inside re_drivers/logs/.
#
KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

.PHONY: all clean
