# MiTEE / Gunyah 相关设备树节点分析

本文覆盖与 MiTEE（小米 TUI/OP-TEE 融合模块 `mitee_dlkm`）及 Gunyah TUI/OEM VM 相关的设备树节点。所有结论均来自静态材料：设备树源文件、内核源码、模块反编译与 ROM 二进制字符串；未在设备上运行时验证的内容均以 `/* UNVERIFIED: ... */` 标出。

## 0. 数据源与复核方法

- 设备树：`/home/kokomi/projects/k90kernel/k90_annibale_dump/info/fdt.dts`（43807 行，SHA-256 `4cf42250c8292eae5eb29f7de0d525b74851a75195447883891f14c0127dbf3e`）；对应 `fdt.dtb`（SHA-256 `03a147dd329143c3bc0e382b729e5f2b058b658ff798b4b3055339c41515d7db`）。本文所有 `行号` 均指 `fdt.dts`。
- 复核：使用 `dtc -I dtb -O dts -o re_drivers/dt/raw/fdt_from_dtb.dts k90_annibale_dump/info/fdt.dtb` 重新生成 DTS，`mitee` 节点（34382-34387）属性一致。`phandle` 引用通过 `re_drivers/dt/raw/dts_index.py` 生成的索引与 `dtsq.py phandle <值>` 解析。
- 原始摘录：`re_drivers/dt/raw/mitee_nodes_raw.txt`（由 `sed` 按行号生成）。
- 驱动反编译：`re_drivers/mitee/decompiled/mitee_dlkm.decomp.c`；模块元数据：`re_drivers/mitee/meta/mitee_dlkm.modinfo.txt`、`...strings.txt`、`...symbols.txt`。
- 内核源码：`/home/kokomi/projects/k90kernel/kernel`（下文的 `gh_*.h`、`qrtr`、`dmesg_dumper.c`、`gh_panic_notifier.c` 等路径均相对该内核根目录）。

## 1. MiTEE 核心节点

### 1.1 `/soc/mitee`（34382-34387，phandle `0x74c`）

```dts
		mitee {
			compatible = "xiaomi,mitee";
			binding-core = <0x04 0x05 0x06>;
			tui-supported;
			phandle = <0x74c>;
		};
```

| 属性 | DT 值 | 驱动读取与语义 |
| --- | --- | --- |
| `compatible` | `"xiaomi,mitee"` | `mitee_parse_dts` 调用 `of_find_compatible_node(0,0,"xiaomi,mitee")` 查找本节点（decomp 934）；失败时打印 `"xiaomi,mitee"` 并进入错误处理（decomp 934-939）。 |
| `binding-core` | `<0x04 0x05 0x06>` | 读取为 u32 数组（decomp 946、955）。驱动逐元素把数值当作 CPU id，而非位掩码：`id < nr_cpu_ids` 时在 `puVar7 + (id >> 6) + 0x3a` 处执行 `*p |= 1 << (id & 0x3f)`（decomp 964-975）。因此该属性表示允许使用 CPU 4、5、6。数组缺失或元素数不大于 0 时，代码改用 `puVar7[0x3a] = ___cpu_online_mask`（decomp 946-988）。 |
| `tui-supported` | 存在、无值 | `of_find_property(lVar8,"tui-supported",0)` 的返回值写入 `*(bool *)(puVar7 + 0x60)`（decomp 992-993）。即仅以属性存在性作为布尔标志。 |
| `phandle` | `<0x74c>` | 该 phandle 在整棵 DT 中只出现一次（34386），没有其它节点引用它。`/soc/mitee` 是被 compatible 查找的节点，而不是被 phandle 引用的目标。 |

说明：该节点没有 `status` 属性，按 Linux 设备树默认规则视为 enabled；驱动使用 `of_find_compatible_node`，也不检查 status。

### 1.2 `/soc/mitee-oemvm`（34389-34395，无 phandle）

```dts
		mitee-oemvm {
			compatible = "xiaomi,mitee-hlos-ipc";
			xiaomi,master;
			gunyah-shm-label = <0x03>;
			peer-name = <0x04>;
			shared-buffer = <0x6a3>;
		};
```

驱动侧入口为 `mitee_msgq_probe`（decomp 4808/4812），其解析逻辑如下（均指 `mitee_dlkm.decomp.c` 行号）：

| 属性 | 解析证据 | 说明 |
| --- | --- | --- |
| `compatible` | `meta/mitee_dlkm.strings.txt` 同时包含 `xiaomi,mitee` 与 `xiaomi,mitee-hlos-ipc`；`mitee_msgq_probe` 解析上述全部属性；`mitee_msgq_driver` 通过 `__platform_driver_register` 注册（decomp 4449）。 | 从静态代码与字符串可确认该驱动存在且解析本节点格式；DTB 中该 compatible 的运行时绑定未在 `/sys` 中验证。 /* UNVERIFIED: /soc/mitee 与 /soc/mitee-oemvm 到 mitee_dlkm 的实际运行时设备绑定未经过运行态确认 */ |
| `xiaomi,master` | `of_find_property(uVar8,"xiaomi,master",0)`（decomp 4860）；缺失时打印错误并返回负值（decomp 4860-4872）。 | 布尔属性，必须存在，用于把该端设为 master。 |
| `gunyah-shm-label` | `of_property_read_u32(..., "gunyah-shm-label", qdev + 0x84, ...)`（decomp 4855）。 | 数值 3。后续在 `mitee_msgq_share_static_mem` 中以 `*(u32 *)(qdev+0x84)` 传给 `mitee_msgq_share_mem_contiguous`（decomp 5324-5333），并在消息路径读取（decomp 5171）。该值属于 Gunyah label 数值空间，驱动仅按 u32 标签使用。 |
| `peer-name` | 读入 `qdev + 0x8c`，读取失败则置 0（decomp 4900）。随后调用 `ghd_rm_get_vmid(peer_name, ...)` 与 `ghd_rm_get_vmid(1, ...)`（decomp 4975）。 | 数值 4。按内核枚举 `GH_OEM_VM = 4`（`include/linux/gunyah/gh_common.h:33-44`），表示 OEM VM；节点命名 `mitee-oemvm`、与其配对的 `gh-secure-vm-loader@1`（firmware `oemvm`、vmid 0x31）一致。运行时 VMID 由 `ghd_rm_get_vmid` 解析。 /* UNVERIFIED: peer-name=4 在运行时经 ghd_rm_get_vmid 解析出的具体 VMID 未在 dmesg/运行态确认 */ |
| `shared-buffer` | `of_parse_phandle(..., "shared-buffer", 0, ...)`（decomp 4878），随后 `of_address_to_resource` 取地址与长度；失败时回退 `dma_alloc_attrs` 分配 4 MiB（decomp 4878-4897）。 | phandle `0x6a3` 解析为 `/reserved-memory/shm@fc000000`（见 2.1），即 `0xfc000000` 起 4 MiB、`no-map`、`gunyah-label = <3>`。 |
| 消息队列 | `gh_msgq_register(5)`（decomp 4908） | 硬编码 msgq label 5。按 `include/linux/gunyah/gh_msgq.h:16-33`，`GH_MSGQ_LABEL_TEST_OEMVM = 5`；DT 中 `qcom,test-msgq-oemvm` 的 `gunyah-label` 也是 5。mitee 对 OEM VM 的静态共享内存/消息即走该 label。 |

模块元数据（`mitee_dlkm.modinfo.txt`）：`author=Linaro`、`description=OP-TEE driver`、`alias=platform:optee`、`author=XiaoMi Limited`、`description=MITEE TUI`、`depends=minidump,gh_rm_drv,secure_buffer,gh_msgq,qcom-scm`、`name=mitee_dlkm`。模块文件位于 `vendor_dlkm/lib/modules/mitee_dlkm.ko`，`modules.load` 中出现两次。

补充：本内核树中 `grep -rn 'gh-msgq-test\|qcom,gh-msgq-test\|gh_msgq_test' kernel/drivers` 没有命中，DT 的 `compatible = "qcom,gh-msgq-test"` 节点在 Linux 内核侧没有找到对应驱动。 /* UNVERIFIED: qcom,test-msgq-oemvm（label 5）与 mitee 硬编码的 gh_msgq_register(5) 是否共用同一 msgq 实例/是否存在注册冲突，未有运行态或驱动实现证据 */

### 1.3 `/soc/mitee` 与 `/soc/mitee-oemvm` 的标签小结

- `gunyah-shm-label = <3>`：作为 RM 静态共享内存/消息标签（驱动变量 `qdev+0x84`）。
- `peer-name = <4>`：OEM VM（枚举 `GH_OEM_VM`）。
- 消息队列 label `5`：`gh_msgq_register(5)`，枚举名为 `GH_MSGQ_LABEL_TEST_OEMVM`。
- `/soc/mitee` 的 CPU 亲和掩码来自 `binding-core = <4 5 6>`，TUI 开关来自 `tui-supported` 存在性。
- 该组节点未引用 `/soc/mitee` 的 phandle `0x74c`；两个节点分别由 compatible 和父/子解析各自使用。

## 2. 相关保留内存（reserved-memory）

### 2.1 `/reserved-memory/shm@fc000000`（719-724，phandle `0x6a3`）

```dts
		shm@fc000000 {
			no-map;
			reg = <0x00 0xfc000000 0x00 0x400000>;
			gunyah-label = <0x03>;
			phandle = <0x6a3>;
		};
```

- 地址范围 `0xfc000000`-`0xfc3fffff`（4 MiB），`no-map`。
- `gunyah-label = <3>` 与 `/soc/mitee-oemvm` 的 `gunyah-shm-label = <3>` 数值一致；`/soc/mitee-oemvm/shared-buffer` 通过 phandle `0x6a3` 指向本节点。驱动在 probe 时以 `of_address_to_resource` 取本节点的 `reg`。
- 全 DT 中 phandle `0x6a3` 只被 `/soc/mitee-oemvm` 的 `shared-buffer` 引用（索引解析）。
- 命名空间提示：本节点的 `gunyah-label` 作为被 `of_address_to_resource` 解析的保留内存标签；同一数值 3 还出现在 `/soc/qcom,qrtr-gunyah-tuivm` 的 `gunyah-label`（该处被当作 doorbell label 使用）。两者是否共用同一全局 label 命名空间，DT 未说明。 /* UNVERIFIED: RM memory label 与 doorbell/msgq 等不同资源类型是否共享同一 Gunyah label 编号空间，未在设备树或已有代码注释中确认 */

### 2.2 其它相关保留内存

| 节点（父路径 `/reserved-memory`） | 行号 | reg/范围 | 关键属性 | phandle | 引用者与用途 |
| --- | --- | --- | --- | --- | --- |
| `trust_ui_vm_region@f3800000` | 605-611 | `0xf3800000` 起 `0x5000000`（80 MiB） | `compatible="shared-dma-pool"`、`reusable`、`alignment=<0 0x400000>` | `0x71` | `gh-secure-vm-loader@0`（trustedvm）的 `memory-region` 第 1 项 |
| `oem_vm_region@f8800000` | 613-618 | `0xf8800000` 起 `0x3800000`（56 MiB） | `no-map`、`alignment=<0 0x400000>` | `0x6a2` | `gh-secure-vm-loader@1`（oemvm）的 `memory-region` 第 1 项 |
| `vm_comm_mem_region` | 620-627 | 动态分配，`size=0x800000`（8 MiB），4 MiB 对齐 | `compatible="shared-dma-pool"`、`reusable` | `0x72` | `gh-secure-vm-loader@0/@1`、`qcom,gunyah-panic-notifier`、`dmesg-dump` |
| `shm@fc000000` | 719-724 | `0xfc000000` 起 `0x400000`（4 MiB） | `no-map`、`gunyah-label=<3>` | `0x6a3` | `/soc/mitee-oemvm` 的 `shared-buffer` |
| `debug_kinfo_region` | 672-677 | 动态分配，`size=0x1000` | `alloc-ranges` 全地址、`no-map` | `0x6a` | `/soc/google,debug-kinfo` 的 `memory-region` |
| `va_md_mem_region` | 679-685 | 动态分配，`size=0x1000000`（16 MiB） | `compatible="shared-dma-pool"`、`reusable` | `0x6b` | `/soc/va_mini_dump` 的 `memory-region` |

说明：以上只列出与 MiTEE/Gunyah VM/minidump 有直接引用关系的区域。`/reserved-memory` 下不存在名称含 `mitee` 的节点；TUI 相关内存通过 `trust_ui_vm_region`、`oem_vm_region` 与 ring 节点体现。

## 3. Trusted UI VM 与 OEM VM（virtio 后端、ring、secure VM loader）

### 3.1 Trusted UI VM 节点与共享缓冲区

```dts
		trust_ui_vm_vblk0_ring {
			size = <0x4000>;
			gunyah-label = <0x11>;
			phandle = <0x6c>;
		};

		trust_ui_vm_vblk1_ring {
			size = <0x4000>;
			gunyah-label = <0x10>;
			phandle = <0x6d>;
		};

		trust_ui_vm_vsock_ring {
			size = <0xc000>;
			gunyah-label = <0x15>;
			phandle = <0x6e>;
		};

		trust_ui_vm_swiotlb {
			size = <0x400000>;
			gunyah-label = <0x12>;
			phandle = <0x6f>;
		};

		qcom,trust_ui_vm {
			vm_name = "trustedvm";
			shared-buffers-size = "", "A@";
			shared-buffers = <0x6c 0x6d 0x6e 0x6f>;
			phandle = <0x70>;
		};

		trust_ui_vm_virt_be0@11 {
			qcom,vm = <0x70>;
			qcom,label = <0x11>;
			phandle = <0x73>;
		};

		trust_ui_vm_virt_be1@10 {
			qcom,vm = <0x70>;
			qcom,label = <0x10>;
			phandle = <0x74>;
		};

		trust_ui_vm_virt_be2@15 {
			qcom,vm = <0x70>;
			qcom,label = <0x15>;
			phandle = <0x75>;
		};

		gh-secure-vm-loader@0 {
			compatible = "qcom,gh-secure-vm-loader";
			qcom,pas-id = <0x1c>;
			qcom,vmid = <0x2d>;
			qcom,firmware-name = "trustedvm";
			qcom,keep-running;
			memory-region = <0x71 0x72>;
			virtio-backends = <0x73 0x74 0x75>;
		};
```

| 节点（父路径 `/soc`） | 行号 | 关键属性 | phandle | 说明 |
| --- | --- | --- | --- | --- |
| `trust_ui_vm_vblk0_ring` | 10395-10399 | `size=0x4000`、`gunyah-label=0x11` | `0x6c` | 被 `qcom,trust_ui_vm` 的 `shared-buffers` 引用 |
| `trust_ui_vm_vblk1_ring` | 10401-10405 | `size=0x4000`、`gunyah-label=0x10` | `0x6d` | 同上 |
| `trust_ui_vm_vsock_ring` | 10407-10411 | `size=0xc000`、`gunyah-label=0x15` | `0x6e` | 同上 |
| `trust_ui_vm_swiotlb` | 10413-10417 | `size=0x400000`、`gunyah-label=0x12` | `0x6f` | 同上 |
| `qcom,trust_ui_vm` | 10419-10424 | `vm_name="trustedvm"`、`shared-buffers-size`、`shared-buffers=<0x6c 0x6d 0x6e 0x6f>` | `0x70` | 四个 ring/swiotlb 的集合；`shared-buffers-size` 见下方说明 |
| `trust_ui_vm_virt_be0@11` | 10426-10430 | `qcom,vm=0x70`、`qcom,label=0x11` | `0x73` | virtio 后端，被 loader 的 `virtio-backends` 引用 |
| `trust_ui_vm_virt_be1@10` | 10432-10436 | `qcom,vm=0x70`、`qcom,label=0x10` | `0x74` | 同上 |
| `trust_ui_vm_virt_be2@15` | 10438-10442 | `qcom,vm=0x70`、`qcom,label=0x15` | `0x75` | 同上 |
| `gh-secure-vm-loader@0` | 10450-10458 | `pas-id=0x1c`、`vmid=0x2d`、`firmware-name="trustedvm"`、`keep-running`、`memory-region=<0x71 0x72>`、`virtio-backends=<0x73 0x74 0x75>` | 无 | 启动 trustedvm；`memory-region` 指向 `trust_ui_vm_region` 与 `vm_comm_mem_region` |

关于 `shared-buffers-size`: `fdt.dts` 中显示为 `"", "A@"` 是源 DTB 中该 32 位单元按字节被 `dtc` 当字符串渲染的结果；用 `fdtget -t x ... /soc/qcom,trust_ui_vm shared-buffers-size` 得到 `414000`（即 `0x414000`），与四个子缓冲大小之和 `0x4000 + 0x4000 + 0xc000 + 0x400000 = 0x414000` 一致。内核 `drivers/virt/gunyah/gh_secure_vm_virtio_backend.c:1017` 读取 `shared-buffers-size` 到 `vm->shmem_size`。

标签说明：ring 的 `gunyah-label`（0x10、0x11、0x12、0x15）与对应 virt_be 的 `qcom,label` 相同；在 `gh_secure_vm_virtio_backend.c` 中，ring 的 `gunyah-label` 读入 `vm->shmem[idx].gunyah_label`（857 行），`virtio-backends` 的 `qcom,label` 用于后端匹配。它们不是 `gh_msgq` 或 `gh_dbl` 标签。

VM 信息：`qcom,trust_ui_vm` 的 `vm_name = "trustedvm"`；`gh-secure-vm-loader@0` 的 `qcom,vmid = 0x2d = 45`、`qcom,pas-id = 0x1c = 28`；其 `qcom,firmware-name` 与 vm_name 相同。按 `enum gh_vm_names` 的 `GH_TRUSTED_VM = 2`，同类节点中的 `peer-name = 2` 指 trusted VM；loader 的 vmid 是该 VM 的 numeric vmid（0x2d）。

### 3.2 OEM VM 节点与共享缓冲区

```dts
		oem_vm_vblk0_ring {
			size = <0x4000>;
			gunyah-label = <0x16>;
			phandle = <0x76>;
		};

		oem_vm_vblk1_ring {
			size = <0x4000>;
			gunyah-label = <0x13>;
			phandle = <0x77>;
		};

		oem_vm_swiotlb {
			size = <0x100000>;
			gunyah-label = <0x14>;
			phandle = <0x78>;
		};

		qcom,oem_vm {
			vm_name = "oemvm";
			shared-buffers-size = <0x108000>;
			shared-buffers = <0x76 0x77 0x78>;
			phandle = <0x79>;
		};

		oem_vm_virt_be0@16 {
			qcom,vm = <0x79>;
			qcom,label = <0x16>;
			phandle = <0x447>;
		};

		oem_vm_virt_be1@13 {
			qcom,vm = <0x79>;
			qcom,label = <0x13>;
			phandle = <0x448>;
		};

		gh-secure-vm-loader@1 {
			compatible = "qcom,gh-secure-vm-loader";
			qcom,pas-id = <0x22>;
			qcom,vmid = <0x31>;
			qcom,firmware-name = "oemvm";
			qcom,keep-running;
			memory-region = <0x6a2 0x72>;
		};
```

| 节点（父路径 `/soc`） | 行号 | 关键属性 | phandle | 说明 |
| --- | --- | --- | --- | --- |
| `oem_vm_vblk0_ring` | 10460-10464 | `size=0x4000`、`gunyah-label=0x16` | `0x76` | 被 `qcom,oem_vm` 的 `shared-buffers` 引用 |
| `oem_vm_vblk1_ring` | 10466-10470 | `size=0x4000`、`gunyah-label=0x13` | `0x77` | 同上 |
| `oem_vm_swiotlb` | 10472-10476 | `size=0x100000`、`gunyah-label=0x14` | `0x78` | 同上 |
| `qcom,oem_vm` | 10478-10483 | `vm_name="oemvm"`、`shared-buffers-size=<0x108000>`、`shared-buffers=<0x76 0x77 0x78>` | `0x79` | 三个缓冲总大小 `0x4000+0x4000+0x100000 = 0x108000`，与属性一致 |
| `oem_vm_virt_be0@16` | 10485-10489 | `qcom,vm=0x79`、`qcom,label=0x16` | `0x447` | virtio 后端 |
| `oem_vm_virt_be1@13` | 10491-10495 | `qcom,vm=0x79`、`qcom,label=0x13` | `0x448` | virtio 后端 |
| `gh-secure-vm-loader@1` | 10497-10504 | `pas-id=0x22`、`vmid=0x31`、`firmware-name="oemvm"`、`keep-running`、`memory-region=<0x6a2 0x72>` | 无 | 启动 oemvm；vmid `0x31 = 49`，pas-id `0x22 = 34` |

`peer-name = 4`（`GH_OEM_VM`）与 `gh-secure-vm-loader@1`（firmware `oemvm`、vmid 0x31）对应；`peer-name = 2`（`GH_TRUSTED_VM`）与 `gh-secure-vm-loader@0`（vmid 0x2d）对应。

### 3.3 其它 Gunyah 辅助节点

| 节点（父路径） | 行号 | 属性摘要 | 解析/用途 |
| --- | --- | --- | --- |
| `/soc/gh-rm-booster` | 10444-10448 | `compatible="qcom,gh-rm-booster"`、`qcom,rm-vmid=<0xff>`、`qcom,rm-affinity-default=<0>` | RM booster 节点；没有 phandle |
| `/soc/qcom,gh-qtimer@1680b000` | 17246-17253 | `compatible="qcom,gh-qtmr"`、`reg=0x1680b000/0x1000`（`reg-names="qtmr-base"`）、`interrupts=<0 0xd 4>`、`qcom,primary` | Gunyah timer；不是 VM 标签节点 |
| `/soc/tlmm-vm-mem-access`（父节点；子节点 `tuivm`） | 7640-7649 | 父：`compatible="qcom,tlmm-vm-mem-access"`、`qcom,master`；`tuivm`：`qcom,label=<8>`、`qcom,vmid=<0x2d>`、`tlmm-vm-gpio-list` 多组 `<tlmm GPIO flags>` | 把 TLMM GPIO 内存访问权限授给 trusted VM；`qcom,label=8` 与 `GH_DBL_OEMVM_QRTR` 同值，但该驱动读取的是 `qcom,label`，并非 `gunyah-label`；具体 label 用途未在本文展开。 /* UNVERIFIED: tlmm-vm-mem-access 中 qcom,label=8 与 doorbell label 枚举是否同一语义，未确认 */ |
| `/soc/qcom,mem-buf` | 7832-7836 | `compatible="qcom,mem-buf"`、`qcom,mem-buf-capabilities="supplier"`、`qcom,vmid=<3>` | 共享内存缓冲供应节点；`mem_buf_vm_init` 把 `qcom,vmid` 直接写入 `current_vmid`（`drivers/soc/qcom/mem_buf/mem-buf-ids.c:295-301`），即该 mem-buf VM 的 VMID |
| `/soc/qcom,mem-buf-msgq` | 7842-7845 | `compatible="qcom,mem-buf-msgq"`、`qcom,msgq-names="trusted_vm", "oem_vm"` | mem-buf 消息队列同时面向 trusted_vm 与 oem_vm |
| `/soc/qcom,secure-buffer` | 7827-7830 | `compatible="qcom,secure-buffer"`、`qcom,vmid-cp-camera-preview-ro` | 安全缓冲区节点；未找到 phandle 引用 |

## 4. Debug / minidump 相关节点

```dts
		google,debug-kinfo {
			compatible = "google,debug-kinfo";
			memory-region = <0x6a>;
		};

		mini_dump_mode {
			compatible = "qcom,minidump";
			status = "ok";
		};

		va_mini_dump {
			compatible = "qcom,va-minidump";
			memory-region = <0x6b>;
			status = "ok";
		};

		qcom,logbuf-vendor-hooks {
			compatible = "qcom,logbuf-vendor-hooks";
			phandle = <0x446>;
		};
```

| 节点（父路径 `/soc`） | 行号 | 说明 |
| --- | --- | --- |
| `google,debug-kinfo` | 10368-10371 | `memory-region=<0x6a>` 指向 `/reserved-memory/debug_kinfo_region`（size 0x1000、no-map） |
| `mini_dump_mode` | 10373-10376 | `qcom,minidump`，`status=ok`；mitee 模块依赖 `minidump` |
| `va_mini_dump` | 10378-10382 | `qcom,va-minidump`，`memory-region=<0x6b>` 指向 `/reserved-memory/va_md_mem_region`（size 0x1000000） |
| `qcom,logbuf-vendor-hooks` | 10384-10387 | phandle `0x446`；无直接引用者（仅本节点 phandle） |

DT 中不存在 `compatible = "qcom,memlog"` 或名称含 `memlog` 的节点；`grep -n 'memlog' fdt.dts` 无命中。mitee 依赖 `minidump`，对应的是 `qcom,minidump` 节点，而不是 memlog 节点。

## 5. Gunyah 测试、doorbell、QRTR 与 hypervisor 节点

```dts
		qcom,test-dbl-tuivm {
			compatible = "qcom,gh-dbl";
			qcom,label = <0x04>;
		};

		qcom,test-dbl-oemvm {
			compatible = "qcom,gh-dbl";
			qcom,label = <0x05>;
		};

		qcom,test-msgq-tuivm {
			compatible = "qcom,gh-msgq-test";
			gunyah-label = <0x04>;
			qcom,primary;
		};

		qcom,test-msgq-oemvm {
			compatible = "qcom,gh-msgq-test";
			gunyah-label = <0x05>;
			qcom,primary;
		};

		qcom,test-large-dmabuf-tuivm {
			compatible = "qcom,gh-large-dmabuf-test";
			gunyah-label = <0x0d>;
			qcom,primary;
		};

		qcom,test-large-dmabuf-oemvm {
			compatible = "qcom,gh-large-dmabuf-test";
			gunyah-label = <0x0e>;
			qcom,primary;
		};

		qcom,gunyah-panic-notifier {
			compatible = "qcom,gh-panic-notifier";
			qcom,primary-vm;
			gunyah-label = <0x09>;
			peer-name = <0x02>;
			memory-region = <0x72>;
			shared-buffer-size = <0x1000>;
		};

		dmesg-dump {
			compatible = "qcom,dmesg-dump";
			qcom,primary-vm;
			gunyah-label = <0x07>;
			peer-name = <0x02>;
			memory-region = <0x72>;
			shared-buffer-size = <0x1000>;
		};

		qcom,qrtr-gunyah-tuivm {
			compatible = "qcom,qrtr-gunyah";
			qcom,master;
			gunyah-label = <0x03>;
			peer-name = <0x02>;
		};

		qcom,qrtr-gunyah-oemvm {
			compatible = "qcom,qrtr-gunyah";
			qcom,master;
			gunyah-label = <0x08>;
			peer-name = <0x04>;
		};
```

| 节点（父路径 `/soc`） | 行号 | 关键值 | 驱动证据/说明 |
| --- | --- | --- | --- |
| `qcom,test-dbl-tuivm` | 17212-17215 | `compatible="qcom,gh-dbl"`、`qcom,label=4` | 测试 doorbell 节点；本内核树未找到匹配 `qcom,gh-dbl` 的驱动（`grep -rn 'qcom,gh-dbl' kernel/drivers` 无命中；见第 7 节说明） |
| `qcom,test-dbl-oemvm` | 17217-17220 | `compatible="qcom,gh-dbl"`、`qcom,label=5` | 同上 |
| `qcom,test-msgq-tuivm` | 17222-17226 | `compatible="qcom,gh-msgq-test"`、`gunyah-label=4`、`qcom,primary` | 测试 msgq 节点；内核树未找到 `qcom,gh-msgq-test` 驱动 |
| `qcom,test-msgq-oemvm` | 17228-17232 | `compatible="qcom,gh-msgq-test"`、`gunyah-label=5`、`qcom,primary` | 同上；label 5 与 mitee 的 `gh_msgq_register(5)` 数值相同 |
| `qcom,test-large-dmabuf-tuivm` | 17234-17238 | `compatible="qcom,gh-large-dmabuf-test"`、`gunyah-label=0xd`、`qcom,primary` | label 0xd 对应 `gh_msgq_label` 的 `GH_MSGQ_LABEL_DMABUF_TEST_TUIVM`（枚举第 13 项）；内核树未找到该 compatible 的驱动 |
| `qcom,test-large-dmabuf-oemvm` | 17240-17244 | `compatible="qcom,gh-large-dmabuf-test"`、`gunyah-label=0xe`、`qcom,primary` | label 0xe 对应 `GH_MSGQ_LABEL_DMABUF_TEST_OEMVM`（第 14 项）；同上 |
| `qcom,gunyah-panic-notifier` | 17255-17262 | `gunyah-label=9`、`peer-name=2`、`memory-region=0x72`、`shared-buffer-size=0x1000`、`qcom,primary-vm` | `gh_panic_notifier.c:579` 读取 `gunyah-label`，585 行作为 `dbl_label`，597 行 `gh_dbl_tx_register`，626 行 `gh_dbl_rx_register`。因此 9 在该驱动中是 doorbell label（枚举 `GH_DBL_VM_PANIC_NOTIFY`），不是 msgq label。`peer-name=2` 为 trusted VM。 |
| `dmesg-dump` | 17264-17271 | `gunyah-label=7`、`peer-name=2`、`memory-region=0x72`、`shared-buffer-size=0x1000`、`qcom,primary-vm` | `dmesg_dumper.c:561` 读取 label，514-515 行注册 tx doorbell，522 行注册 rx doorbell。label 7 对应 `GH_DBL_TUI_DDUMP`。 |
| `qcom,qrtr-gunyah-tuivm` | 17273-17278 | `qcom,master`、`gunyah-label=3`、`peer-name=2` | `net/qrtr/gunyah.c:754` 读取 `gunyah-label` 为 `qdev->label`；779-780 行 `gh_dbl_tx_register(label)`，796 行 `gh_dbl_rx_register(label,...)`；同时第 500 行把 `qdev->label` 传给 `ghd_rm_mem_share`。label 3 对应 `GH_DBL_TUI_QRTR`。 |
| `qcom,qrtr-gunyah-oemvm` | 17722-17727 | `qcom,master`、`gunyah-label=8`、`peer-name=4` | 同驱动；label 8 对应 `GH_DBL_OEMVM_QRTR`，peer-name=4 为 OEM VM。 |

### 5.1 `/hypervisor` 节点（42035-42064，phandle 0x567）

```dts
	hypervisor {
		phandle = <0x567>;
		#address-cells = <0x02>;
		#size-cells = <0x00>;
		compatible = "qcom,gunyah-hypervisor-1.0", "qcom,gunyah-hypervisor", "simple-bus";

		qcom,gh-watchdog {
			phandle = <0x568>;
			compatible = "qcom,gh-watchdog";
			interrupts = <0x00 0x00 0x04>;
		};

		qcom,gunyah-vm {
			compatible = "qcom,gunyah-vm-id-1.0", "qcom,gunyah-vm-id";
			qcom,vmid = <0x03>;
			qcom,vendor = "Qualcomm";
		};

		qcom,resource-manager-rpc@d5cde549d31c87c8 {
			compatible = "gunyah-resource-manager", "qcom,resource-manager-1-0", "qcom,resource-manager";
			reg = <0xd5cde549 0xd31c87c8 0xd5cde549 0xd31c7c2c>;
			interrupts = <0x00 0x3c0 0x01 0x00 0x3c1 0x01>;
			qcom,free-irq-start = <0x3c0>;
			qcom,is-full-duplex;
			qcom,tx-message-size = <0xf0>;
			qcom,rx-message-size = <0xf0>;
			qcom,tx-queue-depth = <0x08>;
			qcom,rx-queue-depth = <0x08>;
		};
	};
```

| 子节点 | 行号 | 摘要 |
| --- | --- | --- |
| `qcom,gh-watchdog` | 42037-42041 | `compatible="qcom,gh-watchdog"`、`interrupts=<0 0 4>`、phandle `0x568` |
| `qcom,gunyah-vm` | 42047-42051 | `compatible="qcom,gunyah-vm-id-1.0","qcom,gunyah-vm-id"`、`qcom,vmid=<3>`、`qcom,vendor="Qualcomm"` |
| `qcom,resource-manager-rpc@d5cde549d31c87c8` | 42053-42063 | `compatible` 三种 RM 兼容串；`reg` 两段；`interrupts` 两个；`qcom,tx/rx-message-size=0xf0`（240 字节，等于 `GH_MSGQ_MAX_MSG_SIZE_BYTES`，`include/linux/gunyah/gh_msgq.h:35`）、队列深度 8 |

`qcom,gunyah-vm` 的 `qcom,vmid=3` 是 hypervisor 节点描述的本 VM id；DT 未给出该 VM 名。该值同时出现在 `/soc/qcom,mem-buf` 的 `qcom,vmid=<3>`。 /* UNVERIFIED: hypervisor/qcom,gunyah-vm 的 vmid=3 对应哪个具名 VM（primary/HLOS 等）未在 DT 明示，未在运行态确认 */

## 6. Gunyah 标签枚举与 VM 名称映射

### 6.1 VM 名称枚举（`include/linux/gunyah/gh_common.h:33-44`）

| 枚举名 | 值 | 对应 DT 使用 |
| --- | --- | --- |
| `GH_SELF_VM` | 0 | 缺省 peer-name（`qrtr_gunyah_probe` 读取失败时置 0） |
| `GH_PRIMARY_VM` | 1 | `ghd_rm_get_vmid(1, ...)`（mitee 等调用） |
| `GH_TRUSTED_VM` | 2 | `peer-name=<2>`：qrtr-gunyah-tuivm、panic-notifier、dmesg-dump |
| `GH_CPUSYS_VM` | 3 | 未在这些节点出现 |
| `GH_OEM_VM` | 4 | `peer-name=<4>`：qrtr-gunyah-oemvm、mitee-oemvm |

### 6.2 `enum gh_msgq_label`（`include/linux/gunyah/gh_msgq.h:16-33`）

| 枚举名 | 值 | DT 中的数值对应 |
| --- | --- | --- |
| `GH_MSGQ_LABEL_RM` | 0 | - |
| `GH_MSGQ_LABEL_MEMBUF` | 1 | - |
| `GH_MSGQ_LABEL_DISPLAY` | 2 | - |
| `GH_MSGQ_LABEL_VSOCK` | 3 | 与 qrtr 的 doorbell label 3 同值（不同驱动语义） |
| `GH_MSGQ_LABEL_TEST_TUIVM` | 4 | `test-msgq-tuivm`、`test-dbl-tuivm` 的 label；`test-msgq-tuivm` 为 msgq 测试，`test-dbl-tuivm` 为 doorbell 测试 |
| `GH_MSGQ_LABEL_TEST_OEMVM` | 5 | `test-msgq-oemvm`、`test-dbl-oemvm`；mitee 的 `gh_msgq_register(5)` |
| `GH_MSGQ_LABEL_MMRM` | 6 | - |
| `GH_MSGQ_LABEL_EVA` | 7 | 与 dmesg 的 doorbell label 7 同值（不同驱动语义） |
| `GH_MSGQ_VCPU_SCHED_TEST` | 8 | 与 qrtr-oemvm/tlmm 的 label 8 同值（不同驱动语义） |
| `GH_MSGQ_VCPU_SCHED_TEST_OEMVM` | 9 | 与 panic-notifier 的 doorbell label 9 同值（不同驱动语义） |
| `GH_MSGQ_LABEL_SMMU_PROXY` | 10 | - |
| `GH_MSGQ_LABEL_RESOURCE_REQUEST` | 11 | - |
| `GH_MSGQ_LABEL_MEMBUF_OEMVM` | 12 | - |
| `GH_MSGQ_LABEL_DMABUF_TEST_TUIVM` | 13 (`0xd`) | `test-large-dmabuf-tuivm` 的 `gunyah-label`；该节点 compatible 为 `gh-large-dmabuf-test`，并非 `gh-msgq-test` |
| `GH_MSGQ_LABEL_DMABUF_TEST_OEMVM` | 14 (`0xe`) | `test-large-dmabuf-oemvm` 的 `gunyah-label`；同上 |

### 6.3 `enum gh_dbl_label`（`include/linux/gunyah/gh_dbl.h:14-26`）

| 枚举名 | 值 | DT/驱动对应 |
| --- | --- | --- |
| `GH_DBL_TUI_LABEL` | 0 | - |
| `GH_DBL_TUI_NEURON_BLK0` | 1 | - |
| `GH_DBL_TUI_NEURON_BLK1` | 2 | - |
| `GH_DBL_TUI_QRTR` | 3 | `qcom,qrtr-gunyah-tuivm` 的 `gunyah-label=3`（`net/qrtr/gunyah.c` 作为 doorbell） |
| `GH_DBL_TEST_TUIVM` | 4 | `qcom,test-dbl-tuivm` 的 `qcom,label=4` |
| `GH_DBL_TEST_OEMVM` | 5 | `qcom,test-dbl-oemvm` 的 `qcom,label=5` |
| `GH_DBL_HW_FENCE` | 6 | - |
| `GH_DBL_TUI_DDUMP` | 7 | `dmesg-dump` 的 `gunyah-label=7` |
| `GH_DBL_OEMVM_QRTR` | 8 | `qcom,qrtr-gunyah-oemvm` 的 `gunyah-label=8` |
| `GH_DBL_VM_PANIC_NOTIFY` | 9 | `qcom,gunyah-panic-notifier` 的 `gunyah-label=9` |

要点：属性名同为 `gunyah-label`，但语义随消费者而变：`qcom,gh-msgq-test` 驱动读取为 msgq label；qrtr-gunyah、dmesg-dump、panic-notifier 读取为 doorbell label；reserved-memory 节点与 `gh-secure-vm-virtio-backend` 则读取为内存/后端 label。上表同值不同语义的项（如 3、8、9）不能互相替代。

## 7. 未找到的节点与缺失文件

- 全 DT 无 `optee`、`linaro,optee-tz`、`memlog`、`tui_*` 节点；`mitee` 只通过模块 alias `platform:optee` 与 OP-TEE 框架衔接，DT 没有 OP-TEE 设备节点。
- 全 DT 中 `compatible = "qcom,gh-dbl"`、`qcom,gh-msgq-test`、`qcom,gh-large-dmabuf-test` 节点存在，但本内核树未找到对应驱动文件（`grep -rn ... kernel/drivers` 无命中）；不能从本内核确认这些测试节点的注册者与 label 消费者的实现。
- `/soc/mitee` 的 phandle `0x74c` 未被任何节点引用；`/soc/mitee-oemvm` 无 phandle。
- `/soc/mitee` 有 `tui-supported`，但 DT 中无其它 TUI 属性或 `tui` 节点。
- 模块 `mitee_dlkm` 的 OF 驱动匹配表未从符号/运行时确认到具体 compatible 绑定；本文的绑定结论来自反编译中的 `of_find_compatible_node(...,"xiaomi,mitee")`、`mitee_msgq_probe` 的解析代码和模块 strings。

## 8. UNVERIFIED 汇总

1. /* UNVERIFIED: /soc/mitee 与 /soc/mitee-oemvm 到 mitee_dlkm 的实际运行时设备绑定未经过运行态确认 */
2. /* UNVERIFIED: peer-name=4 在运行时经 ghd_rm_get_vmid 解析出的具体 VMID 未在 dmesg/运行态确认 */
3. /* UNVERIFIED: qcom,test-msgq-oemvm（label 5）与 mitee 硬编码的 gh_msgq_register(5) 是否共用同一 msgq 实例/是否存在注册冲突，未有运行态或驱动实现证据 */
4. /* UNVERIFIED: qcom,gh-msgq-test、qcom,gh-dbl、qcom,gh-large-dmabuf-test 节点在本内核树中未找到对应驱动，label 消费者与运行时行为未知 */
5. /* UNVERIFIED: RM memory label 与 doorbell/msgq 等不同资源类型是否共享同一 Gunyah label 编号空间，未在设备树或已有代码注释中确认 */
6. /* UNVERIFIED: /soc/tlmm-vm-mem-access 中 qcom,label=8 与 doorbell label 枚举是否同一语义，未确认 */
7. /* UNVERIFIED: hypervisor/qcom,gunyah-vm 的 vmid=3 对应哪个具名 VM（primary/HLOS 等）未在 DT 明示，未在运行态确认 */
上表为正文 UNVERIFIED 条目的汇总；正文中同类标记用于就地说明，实际数量以 `grep -c 'UNVERIFIED'` 为准。

## 9. 结论速查（可引用清单）

以下为可直接引用的压缩要点，证据与展开见对应小节；行号约定同 §0。

1. **MiTEE 核心节点**：`/soc/mitee`（fdt.dts:34382-34387）的 `compatible="xiaomi,mitee"`、`binding-core=<4 5 6>`（按 CPU id 4/5/6 解析为亲和掩码）与 `tui-supported` 由 `mitee_dlkm` 按 compatible 查找并读取（decomp 934、946-988、992-993）；phandle `0x74c` 无引用。（§1.1）
2. **OEM VM IPC**：`/soc/mitee-oemvm`（fdt.dts:34389-34395）`compatible="xiaomi,mitee-hlos-ipc"`、`gunyah-shm-label=3`、`peer-name=4`（`GH_OEM_VM`）、`shared-buffer=<0x6a3>`（解析为 `/reserved-memory/shm@fc000000`，0xfc000000 起 4 MiB、`gunyah-label=3`、`no-map`）与 `xiaomi,master` 由 `mitee_msgq_probe` 读取（4855-4900），消息队列使用 label 5（`gh_msgq_register(5)`，4908；枚举 `GH_MSGQ_LABEL_TEST_OEMVM`）。（§1.2、§2.1）
3. **trustedvm**：`gh-secure-vm-loader@0`（10450-10458）以 firmware `trustedvm`、vmid `0x2d`、pas-id `0x1c` 启动；`qcom,trust_ui_vm`（10419-10424）引用四个共享缓冲，ring label 为 0x10/0x11/0x15、swiotlb 为 0x12，`shared-buffers-size=0x414000` 与四者总大小一致；virtio 后端为 `trust_ui_vm_virt_be0..2`（10426-10442）。（§3.1）
4. **oemvm**：`gh-secure-vm-loader@1`（10497-10504）以 firmware `oemvm`、vmid `0x31`、pas-id `0x22` 启动，`memory-region=<0x6a2 0x72>`；oem vm 的三个共享缓冲总大小 `0x108000`；`peer-name=4` 与 OEM VM 对应。（§3.2、§6.1）
5. **没有 OP-TEE 设备节点**：整棵 DT 无 `optee`/`linaro,optee-tz` 节点，也无 `tui_*` 节点；MiTEE 通过模块 alias `platform:optee` 与 `xiaomi,mitee` compatible 查找接入，TUI 仅由 `/soc/mitee` 的 `tui-supported` 标志指示。（§7）
6. **label 语义不统一**：同名的 `gunyah-label` 在 `qcom,gh-msgq-test`/`mitee-oemvm` 中是 msgq label，在 qrtr-gunyah/dmesg-dump/panic-notifier 中是 doorbell label，在 reserved-memory 与 virtio 后端中是内存/后端 label；数值 3、7、8、9 等跨语义出现，不能互相替代；是否共享全局命名空间未确认。（§2.1、§6.2、§6.3）
7. **测试节点没有对应驱动**：`qcom,gh-dbl`、`qcom,gh-msgq-test`、`qcom,gh-large-dmabuf-test` 节点存在，但本内核树未找到匹配驱动；`qcom,test-msgq-oemvm` 的 label 5 与 mitee 硬编码的 5 同值，是否共用实例/冲突未知。（§5、§7、§8）
8. **QRTR / dmesg / panic 节点均为 doorbell 语义**：qrtr-gunyah-tuivm label 3、qrtr-gunyah-oemvm label 8（`net/qrtr/gunyah.c` 读 label 并注册 doorbell，且把 label 用于 `ghd_rm_mem_share`）；dmesg-dump label 7（`dmesg_dumper.c:561`、514-522）；gunyah-panic-notifier label 9（`gh_panic_notifier.c:579`、585-626）。（§5）
9. **shared-buffers-size 的 DTS 显示问题**：`qcom,trust_ui_vm` 的该属性在 `fdt.dts` 中被 dtc 显示为 `"", "A@"`，`fdtget` 实际读数为 `0x414000`；内核 `gh_secure_vm_virtio_backend.c:1017` 直接读取该属性。（§3.1）
10. **调试与 hypervisor**：`debug_kinfo_region`（phandle 0x6a）与 `va_md_mem_region`（0x6b）分别由 `google,debug-kinfo`/`va_mini_dump` 引用；DT 无 `memlog` 节点；`/hypervisor/qcom,gunyah-vm` 的 `qcom,vmid=3` 未命名，RM 的 tx/rx `message-size=0xf0`（240 字节）与 `GH_MSGQ_MAX_MSG_SIZE_BYTES` 一致；`mem-buf` 也使用 `qcom,vmid=3`。（§4、§5.1、§6.1）

