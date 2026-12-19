# PMIC GLINK、GLINK 与 Gunyah 标签/VM 节点分析

本文覆盖 ADSP PMIC GLINK、GLINK 通道、Gunyah 侧 hypervisor/secure-vm-loader/msgq/dbl/panic/dmesg/qrtr 节点及 label 与 VM 的映射。数据来源：`/home/kokomi/projects/k90kernel/k90_annibale_dump/info/fdt.dts`（43807 行，SHA-256 `4cf42250c8292eae5eb29f7de0d525b74851a75195447883891f14c0127dbf3e`），行号均指该文件；原始摘录 `re_drivers/dt/raw/pmic_glink_raw.txt`。内核源码路径均相对 `/home/kokomi/projects/k90kernel/kernel`。

## 1. ADSP PMIC GLINK

### 1.1 `/soc/qcom,pmic_glink`（13750-13794）

```dts
		qcom,pmic_glink {
			compatible = "qcom,qti-pmic-glink";
			qcom,pmic-glink-channel = "PMIC_RTR_ADSP_APPS";
			qcom,subsys-name = "lpass";
			qcom,protection-domain = "tms/servreg", "msm/adsp/charger_pd";
			depends-on-supply = <0x22>;

			qcom,battery_charger {
				compatible = "qcom,battery-charger";
				status = "disabled";
				phandle = <0x453>;
				qcom,thermal-mitigation-step = <0x7a120>;
				#cooling-cells = <0x02>;
				qcom,wireless-fw-name = "idt9418.bin";
				qcom,ship-mode-immediate;
			};

			mca,adsp_glink {
				compatible = "mca,adsp_glink";
				status = "ok";
				phandle = <0x454>;
			};

			qcom,ucsi {
				compatible = "qcom,ucsi-glink";
				phandle = <0x455>;
				connector { port { endpoint { remote-endpoint = <0x692>; phandle = <0x691>; }; }; };
			};

			qcom,altmode {
				compatible = "qcom,altmode-glink";
				#altmode-cells = <0x01>;
				phandle = <0x456>;
			};
		};
```

| 属性 | 值 | 驱动解析/说明 |
| --- | --- | --- |
| `compatible` | `qcom,qti-pmic-glink` | 由 `drivers/soc/qcom/qti_pmic_glink.c` 处理。 |
| `qcom,pmic-glink-channel` | `"PMIC_RTR_ADSP_APPS"` | 读入 `pgdev->channel_name`（`qti_pmic_glink.c:605-615`）；与 ADSP glink-edge 下 `qcom,pmic_glink_rpmsg` 的 `qcom,glink-channels`（13390 行）同名。 |
| `qcom,subsys-name` | `"lpass"` | 读入 `pgdev->subsys_name`（`qti_pmic_glink.c:617-618`）。 |
| `qcom,protection-domain` | `"tms/servreg"`, `"msm/adsp/charger_pd"` | `qti_pmic_glink.c:621-637`：第 0 个字符串读为 `pdr_service_name`，第 1 个读为 `pdr_path_name`；即 PDR 服务名 `tms/servreg`、路径 `msm/adsp/charger_pd`（ADSP 上的 charger PD）。 |
| `depends-on-supply` | phandle `0x22` | 解析为 `/soc/qcom,ipcc@406000`（`qcom,ipcc`，`#mbox-cells=2`，843-851 行）。 |

子节点：

| 子节点 | 行号 | 关键属性 | phandle | 说明 |
| --- | --- | --- | --- | --- |
| `qcom,battery_charger` | 13757-13765 | `compatible="qcom,battery-charger"`、`status=disabled`、`qcom,thermal-mitigation-step=<0x7a120=500000>`、`#cooling-cells=2`、`qcom,wireless-fw-name="idt9418.bin"`、`qcom,ship-mode-immediate` | `0x453` | 通用 QTI 充电子设备，DT 中显式禁用 |
| `mca,adsp_glink` | 13767-13771 | `compatible="mca,adsp_glink"`、`status=ok` | `0x454` | 小米 mca 的 PMIC glink 客户端；`mca_adsp_glink.ko` 的 strings 含 `pmic_glink_register_client`、`pmic_glink_write`、`mca,adsp_glink` |
| `qcom,ucsi` | 13773-13787 | `compatible="qcom,ucsi-glink"`；`connector/port/endpoint` 的 `remote-endpoint=<0x692>`，自身 endpoint phandle `0x691` | `0x455` | `0x692` 为 `/soc/ssusb@a600000/port/endpoint`（25987-25990 行），两者互连 |
| `qcom,altmode` | 13789-13793 | `compatible="qcom,altmode-glink"`、`#altmode-cells=1` | `0x456` | USB altmode 子设备 |

`qcom,ucsi` 的子节点在原文中按 `connector { port { endpoint { ... } } }` 嵌套；上表代码块为便于阅读合并为一行，属性值未变。

### 1.2 `/soc/qcom,pmic_glink_log`（13796-13892）

该节点同样是 `compatible="qcom,qti-pmic-glink"`，但 `qcom,pmic-glink-channel = "PMIC_LOGS_ADSP_APPS"`；没有 `qcom,subsys-name`、`qcom,protection-domain`、`depends-on-supply` 属性。它是充电日志/调试通道，不是保护域认证通道。

```dts
		qcom,pmic_glink_log {
			compatible = "qcom,qti-pmic-glink";
			qcom,pmic-glink-channel = "PMIC_LOGS_ADSP_APPS";
			qcom,battery_debug { compatible = "qcom,battery-debug"; };
			qcom,charger_ulog_glink { compatible = "qcom,charger-ulog-glink"; };
			qcom,pmic_glink_debug {
				compatible = "qcom,pmic-glink-debug";
				#address-cells = <0x01>; #size-cells = <0x00>;
				depends-on-supply = <0x87>;
				phandle = <0x457>;
				spmi@0 { #address-cells = <0x02>; #size-cells = <0x00>;
					qcom,pmih010x-debug@7 { compatible = "qcom,spmi-pmic"; reg = <0x07 0x00>; qcom,can-sleep; phandle = <0x88>; };
				};
				i2c@106 { #address-cells = <0x01>; #size-cells = <0x00>; qcom,bus-type = "i2c";
					qcom,smb1501@68 { compatible = "qcom,i2c-pmic"; reg = <0x68>; qcom,can-sleep; };
					qcom,smb1501@69 { compatible = "qcom,i2c-pmic"; reg = <0x69>; qcom,can-sleep; };
					qcom,idt9418@3b { compatible = "qcom,i2c-pmic"; reg = <0x3b>; qcom,can-sleep; };
				};
			};
			qcom,glink-adc {
				compatible = "qcom,glink-adc";
				#address-cells = <0x01>; #size-cells = <0x00>; #io-channel-cells = <0x01>;
				status = "ok";
				phandle = <0x458>;
				... 6 个通道节点（见下表） ...
			};
		};
```

以上 debug 子节点在原文中逐行展开（13796-13892），上块压缩了纯嵌套行以便阅读，属性值未改动。

| 子节点 | 行号 | 关键属性/说明 |
| --- | --- | --- |
| `qcom,battery_debug` | 13800-13802 | `compatible="qcom,battery-debug"` |
| `qcom,charger_ulog_glink` | 13804-13806 | `compatible="qcom,charger-ulog-glink"` |
| `qcom,pmic_glink_debug` | 13808-13852 | `compatible="qcom,pmic-glink-debug"`、phandle `0x457`、`depends-on-supply=<0x87>`（`/soc/qcom,spmi@c42d000`，`qcom,spmi-pmic-arb`，11661 行起）；`spmi@0/qcom,pmih010x-debug@7` phandle `0x88`（reg `<7 0>`，`qcom,can-sleep`）；`i2c@106` 下 `qcom,smb1501@68`、`qcom,smb1501@69`、`qcom,idt9418@3b`（均 `qcom,i2c-pmic`、`qcom,can-sleep`） |
| `qcom,glink-adc` | 13854-13891 | `compatible="qcom,glink-adc"`、phandle `0x458`、`#io-channel-cells=1`、`status=ok`；6 个通道见下 |

`qcom,glink-adc` 的通道节点：

| 节点 | reg | label | 行号 |
| --- | --- | --- | --- |
| `smb1501_1_iin` | `0x1066801` | `smb1501_1_iin` | 13862-13865 |
| `smb1501_1_ichg` | `0x1066802` | `smb1501_1_ichg` | 13867-13870 |
| `smb1501_1_die_temp` | `0x1066803` | `smb1501_1_die_temp` | 13872-13875 |
| `smb1501_2_iin` | `0x1066901` | `smb1501_2_iin` | 13877-13880 |
| `smb1501_2_ichg` | `0x1066902` | `smb1501_2_ichg` | 13882-13885 |
| `smb1501_2_die_temp` | `0x1066903` | `smb1501_2_die_temp` | 13887-13890 |

说明：全 DT 中 `qcom,protection-domain` 只出现在 `/soc/qcom,pmic_glink`（13754 行），`qcom,pmic-glink-channel` 只出现在 13752 与 13798 行两个节点。DT 中没有名为 `qcom,pmic-glink` 的节点（只有 `qcom,pmic_glink` 与 `qcom,pmic_glink_log`）。

## 2. GLINK 通道与 GLINK 边缘

### 2.1 `/soc/qcom,glinkpkt`（1101-1209）全部条目

| 子节点 | 行号 | `qcom,glinkpkt-edge` | `qcom,glinkpkt-ch-name` | `qcom,glinkpkt-dev-name` | 附加 |
| --- | --- | --- | --- | --- | --- |
| `qcom,glinkpkt-at-mdm0` | 1104-1108 | mpss | DS | at_mdm0 |  |
| `qcom,glinkpkt-ctrl-cdsp` | 1110-1114 | cdsp | LOOPBACK_CTL_CDSP | glink_pkt_ctrl_cdsp |  |
| `qcom,glinkpkt-data-cdsp` | 1116-1120 | cdsp | LOOPBACK_DATA_CDSP | glink_pkt_data_cdsp |  |
| `qcom,glinkpkt-ctrl-lpass` | 1122-1126 | lpass | LOOPBACK_CTL_LPASS | glink_pkt_ctrl_lpass |  |
| `qcom,glinkpkt-data-lpass` | 1128-1132 | lpass | LOOPBACK_DATA_LPASS | glink_pkt_data_lpass |  |
| `qcom,glinkpkt-ctrl-mpss` | 1134-1138 | mpss | LOOPBACK_CTL_MPSS | glink_pkt_ctrl_mpss |  |
| `qcom,glinkpkt-data-mpss` | 1140-1144 | mpss | LOOPBACK_DATA_MPSS | glink_pkt_data_mpss |  |
| `qcom,glinkpkt-apr-apps2` | 1146-1150 | adsp | apr_apps2 | apr_apps2 |  |
| `qcom,glinkpkt-data40-cntl` | 1152-1156 | mpss | DATA40_CNTL | smdcntl8 |  |
| `qcom,glinkpkt-data1` | 1158-1162 | mpss | DATA1 | smd7 |  |
| `qcom,glinkpkt-data4` | 1164-1168 | mpss | DATA4 | smd8 |  |
| `qcom,glinkpkt-data11` | 1170-1174 | mpss | DATA11 | smd11 |  |
| `qcom,glinkpkt-qmc-dma` | 1176-1181 | mpss | QMC_DMA_LINE | qmc_dma | `qcom,glinkpkt-enable-ch-close;` |
| `qcom,glinkpkt-qmc-cma` | 1183-1188 | mpss | QMC_CMA_LINE | qmc_cma | `qcom,glinkpkt-enable-ch-close;` |
| `qcom,glinkpkt-ims-sub-1` | 1190-1195 | mpss | Ims_dc_sub1 | ims_dc_sub1 | `qcom,glinkpkt-enable-ch-close;` |
| `qcom,glinkpkt-ims-sub-2` | 1197-1202 | mpss | Ims_dc_sub2 | ims_dc_sub2 | `qcom,glinkpkt-enable-ch-close;` |
| `qcom,glinkpkt-xpan_control` | 1204-1208 | adsp | bt_cp_ctrl | bt_cp_ctrl |  |

说明：以上 17 个 glinkpkt 通道中，adsp 边只有 `apr_apps2`（apr_apps2）和 `xpan_control`（bt_cp_ctrl）；没有名称为 `charger_pd`、`VDM`、`PMIC_RTR_ADSP_APPS` 的 glinkpkt 通道。PMIC GLINK 走的是 glink-edge 下的专用 rpmsg 子节点（见 2.2/2.3），而不是 glinkpkt。`/soc/qcom,glink`（1211-1213）只有 `compatible="qcom,glink"`。

### 2.2 GLINK 边缘节点

ADSP 的 `glink-edge`（`/soc/remoteproc-adsp@03000000/glink-edge`，13371-13496，phandle `0x44e`）顶部：

```dts
			glink-edge {
				qcom,remote-pid = <0x02>;
				transport = "smem";
				mboxes = <0x22 0x03 0x00>;
				mbox-names = "adsp_smem";
				interrupt-parent = <0x22>;
				interrupts = <0x03 0x00 0x01>;
				label = "adsp";
				qcom,glink-label = "lpass";
				phandle = <0x44e>;
				qcom,adsp_qrtr { qcom,glink-channels = "IPCRTR"; qcom,net-id = <0x02>; ... };
				qcom,pmic_glink_rpmsg { qcom,glink-channels = "PMIC_RTR_ADSP_APPS"; };
				qcom,pmic_glink_log_rpmsg { qcom,glink-channels = "PMIC_LOGS_ADSP_APPS"; qcom,intents = <0x800 0x05 0xc00 0x03 0x2000 0x01>; };
				qcom,fastrpc { ... qcom,vmids = <0x16 0x25>; ... };
				qcom,gpr { ... qcom,glink-channels = "adsp_apps"; ... };
			};
```

上块对长属性做了省略（仅显示通道名）；完整原文见 13371-13496 或 raw 文件。ADSP glink-edge 的子节点：

| 子节点 | 行号 | `qcom,glink-channels` | 其它关键属性 |
| --- | --- | --- | --- |
| `qcom,adsp_qrtr` | 13382-13387 | IPCRTR | `qcom,net-id=<2>`；节点名与 `qcom,net-id` 表明 QRTR |
| `qcom,pmic_glink_rpmsg` | 13389-13391 | PMIC_RTR_ADSP_APPS | 与 `/soc/qcom,pmic_glink` 的 channel 匹配 |
| `qcom,pmic_glink_log_rpmsg` | 13393-13396 | PMIC_LOGS_ADSP_APPS | 与 `/soc/qcom,pmic_glink_log` 匹配；有 `qcom,intents` |
| `qcom,fastrpc` | 13398-13468 | fastrpcglink-apps-dsp | `qcom,vmids=<0x16 0x25>`、`memory-region=<0x89>`、`label="adsp"` |
| `qcom,gpr` | 13470-13495 | adsp_apps | phandle `0x64a`、`reg=<2>`、`qcom,ch-sched-rt;` |

其它 glink-edge：

| 边缘节点 | 行号 | 顶层属性 | 子节点（行号） |
| --- | --- | --- | --- |
| `/soc/remoteproc-spss@1880000/glink-edge` | 9814-9824 | `remote-pid=8`、`mboxes=<0x22 0x10 0>`、`label="spss"`、`qcom,glink-label="spss"`、`reg=<0x1885008 0x08 0x1885010 0x04>`（`reg-names="qcom,spss-addr", "qcom,spss-size"`） | 无子节点 |
| `/soc/remoteproc-mss@04080000/glink-edge` | 13521-13541 | `remote-pid=1`、`transport="smem"`、`mboxes=<0x22 0x02 0>`、`label="modem"`、`qcom,glink-label="mpss"` | `qcom,modem_qrtr`（13531-13535，IPCRTR）、`qcom,modem_ds`（13537-13540，DS） |
| `/soc/remoteproc-cdsp@32300000/glink-edge` | 13568-13747 | `remote-pid=5`、`transport="smem"`、`mboxes=<0x22 0x06 0>`、`label="cdsp"`、`qcom,glink-label="cdsp"`、phandle `0x451` | `qcom,cdsp_qrtr`（13579-13582，IPCRTR）、`qcom,msm_cdsprm_rpmsg`（13584-13596，cdsprmglink-apps-dsp）、`qcom,fastrpc`（13598-13746，fastrpcglink-apps-dsp）；**没有** pmic_glink 相关子节点 |

ADSP 是 DT 中唯一带 `qcom,pmic_glink_rpmsg`/`qcom,pmic_glink_log_rpmsg` 的边缘；CDSP glink-edge 虽然有 QRTR/fastrpc，但没有 PMIC GLINK 子节点。

### 2.3 全 DT 带 `qcom,glink-channels` 的节点（完整清单）

| 节点 | 行号 | 通道 |
| --- | --- | --- |
| `/soc/remoteproc-adsp@03000000/glink-edge/qcom,adsp_qrtr` | 13382-13387 | IPCRTR |
| `/soc/remoteproc-adsp@03000000/glink-edge/qcom,pmic_glink_rpmsg` | 13389-13391 | PMIC_RTR_ADSP_APPS |
| `/soc/remoteproc-adsp@03000000/glink-edge/qcom,pmic_glink_log_rpmsg` | 13393-13396 | PMIC_LOGS_ADSP_APPS |
| `/soc/remoteproc-adsp@03000000/glink-edge/qcom,fastrpc` | 13398-13468 | fastrpcglink-apps-dsp |
| `/soc/remoteproc-adsp@03000000/glink-edge/qcom,gpr` | 13470-13495 | adsp_apps |
| `/soc/remoteproc-mss@04080000/glink-edge/qcom,modem_qrtr` | 13531-13535 | IPCRTR |
| `/soc/remoteproc-mss@04080000/glink-edge/qcom,modem_ds` | 13537-13540 | DS |
| `/soc/remoteproc-cdsp@32300000/glink-edge/qcom,cdsp_qrtr` | 13579-13582 | IPCRTR |
| `/soc/remoteproc-cdsp@32300000/glink-edge/qcom,msm_cdsprm_rpmsg` | 13584-13596 | cdsprmglink-apps-dsp |
| `/soc/remoteproc-cdsp@32300000/glink-edge/qcom,fastrpc` | 13598-13746 | fastrpcglink-apps-dsp |

## 3. Gunyah 侧节点、标签与 VM

### 3.1 `/hypervisor`（42035-42064，phandle `0x567`）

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

- `qcom,gh-watchdog`（42037-42041）phandle `0x568`、中断 `<0 0 4>`。
- `qcom,gunyah-vm`（42047-42051）：`qcom,vmid=<3>`、`qcom,vendor="Qualcomm"`。DT 未给出该 VM 的名称。 /* UNVERIFIED: hypervisor/qcom,gunyah-vm 的 qcom,vmid=3 对应哪一个具名 VM（primary/HLOS 等）未在 DT 明示，未在运行态确认 */
- `qcom,resource-manager-rpc`（42053-42063）：`qcom,tx/rx-message-size=<0xf0>`（240，等于 `include/linux/gunyah/gh_msgq.h:35` 的 `GH_MSGQ_MAX_MSG_SIZE_BYTES`）、队列深度 8。
- 相关保留内存：`/reserved-memory/gunyah_hyp_region@80000000`（330-334）：`no-map`、`reg=<0x80000000 size 0x1200000>`、phandle `0x35a`；名称表明用于 Gunyah hypervisor 保留区。

### 3.2 Secure VM loader 与 TUI/OEM VM 节点

| 节点（父路径 `/soc` 或 `/reserved-memory`） | 行号 | 关键属性 | phandle |
| --- | --- | --- | --- |
| `/soc/gh-secure-vm-loader@0` | 10450-10458 | `pas-id=0x1c`、`vmid=0x2d`、`firmware-name="trustedvm"`、`keep-running`、`memory-region=<0x71 0x72>`、`virtio-backends=<0x73 0x74 0x75>` | 无 |
| `/soc/gh-secure-vm-loader@1` | 10497-10504 | `pas-id=0x22`、`vmid=0x31`、`firmware-name="oemvm"`、`keep-running`、`memory-region=<0x6a2 0x72>` | 无 |
| `/soc/qcom,trust_ui_vm` | 10419-10424 | `vm_name="trustedvm"`、`shared-buffers=<0x6c 0x6d 0x6e 0x6f>`、`shared-buffers-size`（DTB 实际值 0x414000） | `0x70` |
| `/soc/qcom,oem_vm` | 10478-10483 | `vm_name="oemvm"`、`shared-buffers=<0x76 0x77 0x78>`、`shared-buffers-size=<0x108000>` | `0x79` |
| `/reserved-memory/trust_ui_vm_region@f3800000` | 605-611 | `shared-dma-pool`、`reg=0xf3800000 size 0x5000000`、`reusable`、`alignment=4MiB` | `0x71` |
| `/reserved-memory/oem_vm_region@f8800000` | 613-618 | `no-map`、`reg=0xf8800000 size 0x3800000`、`alignment=4MiB` | `0x6a2` |
| `/reserved-memory/vm_comm_mem_region` | 620-627 | `shared-dma-pool`、`size=0x800000`、`reusable`、4MiB 对齐 | `0x72` |

VM 名称/编号：trustedvm 使用 `vmid=0x2d=45`、`pas-id=0x1c=28`；oemvm 使用 `vmid=0x31=49`、`pas-id=0x22=34`。这两组 loader 分别由 `peer-name=2`（`GH_TRUSTED_VM`）与 `peer-name=4`（`GH_OEM_VM`）的节点引用。`qcom,trust_ui_vm`/`qcom,oem_vm` 的 ring 标签与 `shared-buffers` 见 `mitee_nodes.md` 第 3 节；这些标签被 `gh_secure_vm_virtio_backend.c` 作为 shmem 的 `gunyah-label` 读取（857 行），不是 msgq/dbl 标签。

### 3.3 `gunyah-label` / `qcom,label` 节点与消费者

```dts
		qcom,test-dbl-tuivm { compatible = "qcom,gh-dbl"; qcom,label = <0x04>; };
		qcom,test-dbl-oemvm { compatible = "qcom,gh-dbl"; qcom,label = <0x05>; };
		qcom,test-msgq-tuivm { compatible = "qcom,gh-msgq-test"; gunyah-label = <0x04>; qcom,primary; };
		qcom,test-msgq-oemvm { compatible = "qcom,gh-msgq-test"; gunyah-label = <0x05>; qcom,primary; };
		qcom,test-large-dmabuf-tuivm { compatible = "qcom,gh-large-dmabuf-test"; gunyah-label = <0x0d>; qcom,primary; };
		qcom,test-large-dmabuf-oemvm { compatible = "qcom,gh-large-dmabuf-test"; gunyah-label = <0x0e>; qcom,primary; };
		qcom,gunyah-panic-notifier { compatible = "qcom,gh-panic-notifier"; qcom,primary-vm; gunyah-label = <0x09>; peer-name = <0x02>; memory-region = <0x72>; shared-buffer-size = <0x1000>; };
		dmesg-dump { compatible = "qcom,dmesg-dump"; qcom,primary-vm; gunyah-label = <0x07>; peer-name = <0x02>; memory-region = <0x72>; shared-buffer-size = <0x1000>; };
		qcom,qrtr-gunyah-tuivm { compatible = "qcom,qrtr-gunyah"; qcom,master; gunyah-label = <0x03>; peer-name = <0x02>; };
		qcom,qrtr-gunyah-oemvm { compatible = "qcom,qrtr-gunyah"; qcom,master; gunyah-label = <0x08>; peer-name = <0x04>; };
```

上块为便于阅读压缩了每个节点为一行，行号与完整原文：test-dbl 17212-17220、test-msgq 17222-17232、test-large-dmabuf 17234-17244、panic-notifier 17255-17262、dmesg-dump 17264-17271、qrtr-gunyah-tuivm 17273-17278、qrtr-gunyah-oemvm 17722-17727。

| 节点 | 行号 | 属性 | 值 | 驱动消费者与语义 |
| --- | --- | --- | --- | --- |
| `/reserved-memory/shm@fc000000` | 719-724 | `gunyah-label` | 3 | 被 `/soc/mitee-oemvm/shared-buffer` 引用；mitee 将其作为共享内存标签传给 `mitee_msgq_share_static_mem`（decomp 5324-5333）。属于 RM 内存标签，不是 doorbell/msgq |
| `/soc/trust_ui_vm_vblk0_ring` | 10395-10399 | `gunyah-label` | 0x11 | 读入 `gh_secure_vm_virtio_backend.c:857` 的 `shmem[idx].gunyah_label`；RM/virtio 共享内存标签 |
| `/soc/trust_ui_vm_vblk1_ring` | 10401-10405 | `gunyah-label` | 0x10 | 同上 |
| `/soc/trust_ui_vm_vsock_ring` | 10407-10411 | `gunyah-label` | 0x15 | 同上 |
| `/soc/trust_ui_vm_swiotlb` | 10413-10417 | `gunyah-label` | 0x12 | 同上 |
| `/soc/oem_vm_vblk0_ring` | 10460-10464 | `gunyah-label` | 0x16 | 同上 |
| `/soc/oem_vm_vblk1_ring` | 10466-10470 | `gunyah-label` | 0x13 | 同上 |
| `/soc/oem_vm_swiotlb` | 10472-10476 | `gunyah-label` | 0x14 | 同上 |
| `/soc/qcom,test-dbl-tuivm` | 17212-17215 | `qcom,label` | 4 | compatible `qcom,gh-dbl`；数值对应 `GH_DBL_TEST_TUIVM`。内核树无 `qcom,gh-dbl` 驱动 |
| `/soc/qcom,test-dbl-oemvm` | 17217-17220 | `qcom,label` | 5 | 对应 `GH_DBL_TEST_OEMVM` |
| `/soc/qcom,test-msgq-tuivm` | 17222-17226 | `gunyah-label` | 4 | 对应 `GH_MSGQ_LABEL_TEST_TUIVM`；`gh_msgq` label 枚举 |
| `/soc/qcom,test-msgq-oemvm` | 17228-17232 | `gunyah-label` | 5 | 对应 `GH_MSGQ_LABEL_TEST_OEMVM`；mitee 硬编码 `gh_msgq_register(5)` |
| `/soc/qcom,test-large-dmabuf-tuivm` | 17234-17238 | `gunyah-label` | 0xd | 数值对应 `GH_MSGQ_LABEL_DMABUF_TEST_TUIVM`；compatible 为 `gh-large-dmabuf-test`，非 `gh-msgq-test` |
| `/soc/qcom,test-large-dmabuf-oemvm` | 17240-17244 | `gunyah-label` | 0xe | 数值对应 `GH_MSGQ_LABEL_DMABUF_TEST_OEMVM` |
| `/soc/qcom,gunyah-panic-notifier` | 17255-17262 | `gunyah-label` | 9 | `gh_panic_notifier.c:579` 读取，585 行作 `dbl_label`，597/626 行注册 tx/rx doorbell；对应 `GH_DBL_VM_PANIC_NOTIFY` |
| `/soc/dmesg-dump` | 17264-17271 | `gunyah-label` | 7 | `dmesg_dumper.c:561` 读取，514-515/522 行注册 tx/rx doorbell；对应 `GH_DBL_TUI_DDUMP` |
| `/soc/qcom,qrtr-gunyah-tuivm` | 17273-17278 | `gunyah-label` | 3 | `net/qrtr/gunyah.c:754` 读取为 `qdev->label`；779-796 行作 doorbell 注册（`GH_DBL_TUI_QRTR`）；同文件 500 行又把它传给 `ghd_rm_mem_share` |
| `/soc/qcom,qrtr-gunyah-oemvm` | 17722-17727 | `gunyah-label` | 8 | 对应 `GH_DBL_OEMVM_QRTR`；peer-name=4 |
| `/soc/tlmm-vm-mem-access/tuivm` | 7644-7649 | `qcom,label` | 8 | 非 `gunyah-label`；`drivers/soc/qcom/gh_tlmm_vm_mem_access.c:328` 读取 `qcom,label`；`qcom,vmid=<0x2d>`（trusted VM）。与 doorbell label 8 是否同义未确认 |
| `/soc/trust_ui_vm_virt_be0@11` / `@10` / `@15` / `oem_vm_virt_be0@16` / `@13` | 10426-10495 | `qcom,label` | 0x11 / 0x10 / 0x15 / 0x16 / 0x13 | 与对应 ring 的 `gunyah-label` 相同；virtio 后端标签 |

注意同名属性在不同驱动中语义不同：`gh-msgq-test` 使用 msgq label 枚举；panic-notifier/dmesg-dump/qrtr-gunyah 使用 doorbell label 枚举；mitee 的 shm 与 secure-vm-virtio-backend 使用 RM 内存/virtio 标签。因此“值相同”不代表“同一枚举”。 /* UNVERIFIED: 上述不同资源类型的 label（如值 3 同时用于 RM memory label 与 GH_DBL_TUI_QRTR；值 8 同时用于 GH_DBL_OEMVM_QRTR 与 GH_MSGQ_VCPU_SCHED_TEST 等）是否共享同一个 Gunyah 全局命名空间，DT 与现有头文件未说明 */

### 3.4 VM 名称、`peer-name` 与枚举映射

`include/linux/gunyah/gh_common.h:33-44` 的 `enum gh_vm_names`：

| 枚举 | 值 | DT 中的使用 |
| --- | --- | --- |
| `GH_SELF_VM` | 0 | `qrtr_gunyah_probe` 在 `peer-name` 读取失败时默认使用 |
| `GH_PRIMARY_VM` | 1 | mitee 等驱动的 `ghd_rm_get_vmid(1, ...)`；DT 中无 peer-name=1 |
| `GH_TRUSTED_VM` | 2 | panic-notifier、dmesg-dump、qrtr-gunyah-tuivm 的 `peer-name=2`（trustedvm） |
| `GH_CPUSYS_VM` | 3 | 这些节点未出现 |
| `GH_OEM_VM` | 4 | mitee-oemvm、qrtr-gunyah-oemvm 的 `peer-name=4`（oemvm） |

| 对象 | VM 名/标识 | 证据 |
| --- | --- | --- |
| trusted VM | 名称 `trustedvm`，vmid `0x2d=45`，pas-id `0x1c=28` | `qcom,trust_ui_vm.vm_name`（10420 行）、`gh-secure-vm-loader@0`（10450-10458）、`peer-name=2` |
| OEM VM | 名称 `oemvm`，vmid `0x31=49`，pas-id `0x22=34` | `qcom,oem_vm.vm_name`（10479 行）、`gh-secure-vm-loader@1`（10497-10504）、`peer-name=4` |
| mem-buf VM | `qcom,vmid=3` | `/soc/qcom,mem-buf`（7832-7836）；`mem_buf_vm_init` 把该值写入 `current_vmid`（`drivers/soc/qcom/mem_buf/mem-buf-ids.c:295-301`） |
| hypervisor 自述 VM | `qcom,vmid=3` | `/hypervisor/qcom,gunyah-vm`（42047-42051）；DT 未命名 |

`peer-name` 到 VM 名的对应来自内核枚举；运行时驱动还会调用 `ghd_rm_get_vmid` 做转换。 /* UNVERIFIED: peer-name=2/4 在运行时经 ghd_rm_get_vmid 解析出的实际 VMID 未在 dmesg/运行态逐项确认 */

### 3.5 其它相关节点

- `/soc/qcom,mem-buf-msgq`（7842-7845）：`qcom,msgq-names="trusted_vm", "oem_vm"`，把 mem-buf 消息队列同时注册给 trusted_vm 与 oem_vm；对应 `peer-name` 2/4 的两个 VM。
- `/soc/qcom,secure-buffer`（7827-7830）：`qcom,vmid-cp-camera-preview-ro`；无 phandle 引用。
- `/soc/gh-rm-booster`（10444-10448）：`qcom,rm-vmid=<0xff>`、`qcom,rm-affinity-default=0`。
- `/soc/qcom,gh-qtimer@1680b000`（17246-17253）：`qcom,gh-qtmr`、`reg=0x1680b000/0x1000`、`interrupts=<0 0xd 4>`、`qcom,primary`。
- `/soc/tlmm-vm-mem-access`（7640-7649）：父节点 `qcom,master`，子节点 `tuivm` 列出一组 `tlmm-vm-gpio-list`（多个 `<tlmm GPIO flags>`），`qcom,label=8`、`qcom,vmid=0x2d`。
- 测试类节点（`qcom,gh-dbl`、`qcom,gh-msgq-test`、`qcom,gh-large-dmabuf-test`）在本内核树中未找到匹配驱动（`grep -rn 'qcom,gh-dbl\|qcom,gh-msgq-test\|qcom,gh-large-dmabuf-test' drivers net` 无命中）。 /* UNVERIFIED: 这些测试节点的实际消费者驱动及 label 语义未从本内核树确认 */

## 4. mca 与 ADSP PD/VDM 的关系

- `/soc/qcom,pmic_glink/mca,adsp_glink`（13767-13771）compatible `mca,adsp_glink`、status ok、phandle `0x454`。
- `mca_adsp_glink.ko`（modinfo `description=mca glink driver`，depends `mca_log,qti_pmic_glink`）的 strings 含 `pmic_glink_register_client`、`pmic_glink_write`；它作为 `/soc/qcom,pmic_glink` 子节点注册 PMIC GLINK 客户端。
- `mca_strategy_pd_auth`（33887-33891）对应 `mca_pd_auth.ko`（strings `mca,strategy_pd_auth`、`strategy_pd_auth_set_vdm_cmd`、`USBPD_UVDM_AUTHENTICATION` 等）；`mca_qcom_pd_protocol`（33669-33673）对应 `qcom_adsp_pd_protocol.ko`（strings `mca,adsp_pd_protocol`、`adsp_pd_protocol_request_vdm_cmd`、`USBPD_UVDM_*`）。这两条链通过 ADSP PD/GLINK 通路完成 USB PD 的 VDM/UVDM 认证。
- `qcom,battery_charger` 子节点（通用 QTI 充电器）在 DT 中 `status = disabled`；与 `mca,adsp_glink`（ok）并存。该禁用状态的实际影响（是否被 overlay 覆盖或由 mca 接管）未在运行态确认。 /* UNVERIFIED: PMIC GLINK 的 PD/VDM 认证在实际运行中是否完全经由 mca,adsp_glink 完成，未通过日志/抓包确认 */

## 5. UNVERIFIED 汇总

1. /* UNVERIFIED: hypervisor/qcom,gunyah-vm 的 qcom,vmid=3 对应哪一个具名 VM（primary/HLOS 等）未在 DT 明示，未在运行态确认 */
2. /* UNVERIFIED: peer-name=2/4 在运行时经 ghd_rm_get_vmid 解析出的实际 VMID 未在 dmesg/运行态逐项确认 */
3. /* UNVERIFIED: 上述不同资源类型的 label（如值 3 同时用于 RM memory label 与 GH_DBL_TUI_QRTR；值 8 同时用于 GH_DBL_OEMVM_QRTR 与 GH_MSGQ_VCPU_SCHED_TEST 等）是否共享同一个 Gunyah 全局命名空间，DT 与现有头文件未说明 */
4. /* UNVERIFIED: 这些测试节点的实际消费者驱动及 label 语义未从本内核树确认 */
5. /* UNVERIFIED: PMIC GLINK 的 PD/VDM 认证在实际运行中是否完全经由 mca,adsp_glink 完成，未通过日志/抓包确认 */
6. /* UNVERIFIED: qcom,battery_charger 子节点 status=disabled 的实际影响（是否被 overlay 覆盖或由 mca 接管）未在运行态确认 */

正文中可能还有同类 UNVERIFIED 标记用于就地说明；实际计数以 `grep -c 'UNVERIFIED'` 为准。
