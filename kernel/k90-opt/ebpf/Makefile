# Linux 6.18 eBPF 离线构建（CO-RE）
#
# 编译只需系统 clang/llvm（本仓库自带 6.18 最小 vmlinux.h；进桌面后可用真机 BTF 覆盖）
#   make
# 真机 BTF 重新生成完整 vmlinux.h（可选，需要 bpftool）：
#   bpftool btf dump file /sys/kernel/btf/vmlinux format c > vmlinux.h
CLANG ?= clang
LLVM_OBJDUMP ?= llvm-objdump
READELF ?= readelf
BPFTOOL ?= bpftool
ARCH := arm64
SRCARCH := arm64
VMLINUX_H ?= vmlinux.h

CFLAGS := -g -O2 -target bpf -mcpu=v3 -D__TARGET_ARCH_$(ARCH) -I. -Wall -Wno-unused-command-line-argument
TARGETS := scx_sm8750.bpf.o binder_monitor.bpf.o

.PHONY: all clean vmlinux verify

all: $(TARGETS)

$(TARGETS): %.bpf.o: %.bpf.c $(VMLINUX_H) k90_bpf_common.h
	$(CLANG) $(CFLAGS) -c $< -o $@

vmlinux:
	@echo "从 6.18 vmlinux/BTF 生成完整 vmlinux.h："
	@echo "  $(BPFTOOL) btf dump file <vmlinux|/sys/kernel/btf/vmlinux> format c > $(VMLINUX_H)"

verify: all
	@for f in $(TARGETS); do \
		echo "== $$f =="; \
		$(READELF) -S $$f | grep -E 'struct_ops|license|BTF' || true; \
		$(READELF) -x .license $$f | grep -q GPL && echo "license: GPL OK"; \
		$(LLVM_OBJDUMP) -h $$f | grep -E 'struct_ops|license|BTF' || true; \
	done

clean:
	rm -f *.bpf.o
