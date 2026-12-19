# HAL 交叉验证（MiTEE / TEE / TUI / mca 充电）

本文以 `rom/unpacked` 中的用户态二进制、库、init rc、ueventd、SELinux 策略与内核/反编译代码交叉核对 MiTEE、TEE、TUI 及 mca 充电 HAL。ROM 根目录：`/home/kokomi/projects/k90kernel/rom/unpacked`；以下 `odm/...`、`vendor/...` 路径均相对该根目录。

## 0. 搜索范围、命令与局限

- 关键词搜索：`LC_ALL=C grep -rlaE 'mitee|MITEE|tui_shm|/dev/tui|/dev/mitee|/dev/teepriv|/dev/mca|/dev/mi_pps|TEE_IOC_' vendor/lib64 odm/lib64 odm/bin odm/vendor vendor/bin`，并扫描 `vendor/etc`、`odm/etc`、`vendor/odm` 下的 rc/selinux 等文本，结果保存在 `re_drivers/dt/raw/hal_grep_hits.txt`。
- 命中：直接关键字命中的二进制为 5 个（`odm/lib64/libteecli.so`、`odm/bin/tee-supplicant`、`odm/lib64/vendor.xiaomi.hardware.otrpagent@2.0-impl.so`、`odm/bin/miteelog`、`odm/bin/mitee_shell`）；etc 侧命中 10 个文件（SELinux 上下文/策略与 5 个 rc 文件，见 `raw/hal_grep_hits.txt` 的 `=== etc ===` 段）。
- 依赖补查：对包含 `libteecli.so` 的库/可执行文件做 `DT_NEEDED` 搜索，并检查候选目录 `vendor/lib64`、`vendor/lib`、`odm/lib64`、`odm/lib`、`odm/bin`、`odm/bin/hw`、`vendor/etc`、`odm/etc` 的 TEE/MITEE/TUI 字符串；据此纳入 `libmiface.so`、`libmisecmedia.so`、`libmseccam.so`、`mseccam`、`misecmedia`、`mitee_info` 等组件。
- 额外尝试对 `odm/lib`、`vendor/lib`、`vendor/apex`、`system_partial`、`system_ext_partial`、`product_partial` 执行全量关键字重扫（`grep -rlasE ...`），命令以退出码 2 结束且无输出；因此这些目录仅做了定向/依赖检查，未形成全量保证。 /* UNVERIFIED: 上述额外目录的全量字符串扫描未成功（grep 退出码 2、无输出），不能断言其中不存在其它 MITEE/TUI 客户端或 ioctl 常量 */
- 解包完整性限制：`vendor/bin` 为空（`find vendor/bin -type f | wc -l` = 0）；`vendor/bin/hw/mifaced`、`vendor/bin/hw/vendor.xiaomi.hardware.micharge-service` 不存在；`/odm/bin/vendor.xiaomi.hardware.mitrustedui-service` 不存在（但 SELinux 文件上下文与会话上下文有声明）；根目录 `init.rc` 也不在解包中。
- 因此，本报告对缺失文件的运行时行为只能标注为未验证；所有大小/SHA-256 均在本轮对文件重新计算。

## HAL 交叉总表：DT 节点 → 驱动 → HAL 接口/权限

下表把 DT 节点、内核驱动/反编译证据、用户态 HAL 接口与权限证据放在一起；详细论证见 `dt/mitee_nodes.md`、`dt/cp_nodes.md`、`dt/pmic_glink_nodes.md` 及本文后续章节。

| 子系统 | DT 节点/属性（fdt.dts 行号） | 内核驱动证据 | 用户态 HAL/接口 | 权限、属性与 init/ueventd 证据 | 未验证点 |
| --- | --- | --- | --- | --- | --- |
| MiTEE TEE 核心 | `/soc/mitee`（34382-34387）：`compatible="xiaomi,mitee"`、`binding-core=<4 5 6>`、`tui-supported` | `mitee_parse_dts`：compatible 查找（decomp 934）、binding-core（946-988）、tui-supported（992-993）；`mitee_msgq_probe`（4808 起）；模块 alias `platform:optee`；TEE UAPI `kernel/include/uapi/linux/tee.h` | libteecli（TEEC API）打开 `/dev/tee%zu` 并检查 `optee-tz`；tee-supplicant 打开 `/dev/teepriv%zu`；otrpagent/miface/mseccam/misecmedia 经 libteecli 间接访问 | `/dev/tee0`、`/dev/teepriv0` 由 `tee-supplicant.rc:21-25` 设为 0660 system:system；SELinux `mitee_client_device`（`vendor_file_contexts:1092/1138`）；属性 `vendor.teefs_state`（`vendor_property_contexts:1092`） | 0xc018a408 无内核分支；多索引设备（tee1+）权限未知；TEE/TUI 的 TA/UUID 对应未在运行态确认 |
| MiTEE OEM VM IPC | `/soc/mitee-oemvm`（34389-34395）：`gunyah-shm-label=3`、`peer-name=4`、`shared-buffer=<0x6a3>`、`xiaomi,master`；`/reserved-memory/shm@fc000000`（719-724，label 3、0xfc000000+4 MiB） | `mitee_msgq_probe`：gunyah-shm-label（4855）、xiaomi,master（4860）、shared-buffer（4878）、peer-name（4900）、`gh_msgq_register(5)`（4908）；`mitee_msgq_share_mem_contiguous`（5324-5333） | 无 `/dev` 节点；HAL 不直接访问该 IPC（具体 TEE/TA/VM 客户端未确认） | `/reserved-memory/shm@fc000000` 为 `no-map`；节点无 init/ueventd 权限条目 | peer-name=4 的运行态 VMID；label 5 与 `test-msgq-oemvm` 是否共用同一 msgq；RM memory label 与 msgq/doorbell 的编号空间 |
| TUI 设备 | `/soc/mitee` 的 `tui-supported`；无独立 TUI 设备节点 | `mitee_tui_init`（9583）创建 `mitee-tui`/`mitee-tui-supp`（cdev 9601-9621）；两者共用 `tui_fops`；`tui_ioctl`（9704-9789）支持 0x7401-0x7408 | 存在 `/dev/mitee-tui`、`/dev/mitee-tui-supp`；`mitrustedui-service` 不在解包；已检可执行/库中未见 0x740x 调用证据；OTRP agent 含 `TUIManager` 等符号 | SELinux `mitee_tui_device`（`vendor_file_contexts:1151/1218`）；仅 `hal_mitrustedui_default` 被允许；`vendor_service_contexts:171-172`；ueventd 无条目，init rc 无 chmod/chown | 实际用户态调用者、0x740x 参数/路径、两设备 mode/owner |
| trustedvm / TUI VM | `trust_ui_vm_region@f3800000`（605-611）、`qcom,trust_ui_vm`（10419-10424）、`gh-secure-vm-loader@0`（10450-10458） | `gh_secure_vm_virtio_backend.c:857` 读 ring 的 gunyah-label，1017 读 `shared-buffers-size`；loader trustedvm vmid 0x2d/pas-id 0x1c | 无用户态字符设备；trustedvm 的 virtio 后端与 TUI 运行环境相关（HAL 交互未验证） | `/data/vendor/tui` 的 SELinux 类型 `vendor_tui_data_file`（`vendor_file_contexts:603`）；无额外 init 权限条目 | 共享内存标签语义、TUI TA 与 HAL 的交互 |
| PMIC GLINK | `/soc/qcom,pmic_glink`（13750-13794）、`/soc/qcom,pmic_glink_log`（13796-13892）、ADSP glink-edge（13371-13496）等 | `qti_pmic_glink.c:605-637` 解析 channel/subsys/protection-domain；源码中未见 misc/cdev/字符设备注册或 ioctl 回调；客户端为 `mca_adsp_glink.ko`、`mca_pd_auth.ko`、`qcom_adsp_pd_protocol.ko` 等内核模块 | 无 `/dev/pmic_glink` 用户接口（本次未找到设备注册）；mca 用户侧未见 `/dev` 节点，权限配置集中在 sysfs | 无 PMIC GLINK 的 init/ueventd 设备权限；mca 的 sysfs 权限由 `micharge-service.rc` 管理 | PD/VDM 认证实际链路；`qcom,battery_charger` 子节点 disabled 的影响 |
| mca 充电 / I2C | `i2c@a94000`（24924-24941）、`sc8585_master@6e`（24961-24980）、`bq27z561_standlone@55`（24943-24959）、mca 节点 33629-34318 | `i2c-qcom-geni.c:925`；sc8581 `parse_dt`（387-427）、中断注册（536-556）；bq27z561 模块；48 个 `mca_*.ko` | 无 `/dev/mca` 或 `/dev/mi_pps` 字符串；用户态通过 `/sys/class/xm_power/*` 与 `/sys/class/usb_enhance/*`；micharge HAL 二进制缺失 | `vendor.xiaomi.hardware.micharge-service.rc` 1-218 行 chown/chmod；`/vendor/bin` 为空 | Linux i2c 总线号、实际芯片类型、阈值单位、bus-ovp 映射、HAL 实现缺失 |

补充：

- `/dev/tee0`、`/dev/teepriv0` 的 0660 system:system 是 rc 中显式给出的唯一两个 TEE 设备权限；libteecli 与 tee-supplicant 的代码循环支持 `/dev/tee%zu`、`/dev/teepriv%zu` 多索引，但其它的索引没有对应权限证据。 /* UNVERIFIED: libteecli/tee-supplicant 支持多个索引（tee0..tee9/teepriv0..），但解包 rc 只对 /dev/tee0 与 /dev/teepriv0 设置了 0660 system:system，其它索引的设备权限未知 */
- `/dev/0:0:0:49476` 的 0660 规则仅出自 `tee-supplicant.rc`，本次未在已扫描组件中确认其创建者/用途（不作推断）。

### 相关属性

| 属性 | 设置/触发证据 | 消费者/用途 | SELinux context |
| --- | --- | --- | --- |
| `vendor.teefs_state` | `tee-supplicant.rc:27` 设置为 `ready` | 未见 TEE/MITEE 客户端消费证据（本次扫描） | `vendor_mitee_prop`（`vendor_property_contexts:1092`） |
| `vendor.mitee_vm.boot_completed` | 未在解包 rc 中找到 setprop | 触发 `miteelog`、`miface`、`mseccam`、`misecmedia` 启动（各 rc） | 同上（1095） |
| `ro.vendor.mitee_support` | rc 中无 setprop | 未见消费证据 | 1094 |
| `ro.boot.tee_type` | rc 中无 setprop | 与 TEE 选择相关（未在已检组件中确认） | 1093 |
| `vendor.mitee_vm.rpmb_state` | 未找到 setprop | 未找到消费证据 | 1096 |
| `ro.vendor.miface.started` | 未在 rc 中找到 setprop | `miface_start_wait_mitee_boot_completed.rc:1` 条件 | `vendor_miface_prop`（`vendor_property_contexts:1243` 前缀匹配） |
| `vendor.mseccam.auto.start` | 未在 rc 中找到 setprop | `mseccam.rc:1` 条件 | `vendor_mseccam_prop`（`vendor_property_contexts:1237`） |

说明：上表仅列本次在 rc/SELinux 中实际看到或明确未找到的证据；属性运行时读写者需用 `getprop`/运行态日志进一步确认。 /* UNVERIFIED: vendor.mitee_vm.boot_completed、ro.vendor.miface.started、vendor.mseccam.auto.start 等启动条件属性的设置者，以及 vendor.teefs_state、ro.boot.tee_type、ro.vendor.mitee_support、vendor.mitee_vm.rpmb_state 的运行时消费者，均未在解包 rc/二进制中完整确认 */

## 1. 用户态组件清单

| 文件 | 大小 (B) | SHA-256 | 证据/角色 |
| --- | --- | --- | --- |
| `odm/lib64/libteecli.so` | 51560 | `7ca0e520dc582c8b2700a6ac490c9da6ed1d44724db7e4c73ade7357b368a65f` | 导出全部 `TEEC_*` API；`NEEDED` 仅 liblog/libc++/libc/libm/libdl；是唯一直接打开 `/dev/tee%zu` 并执行 TEE_IOC 的用户库（见第 2 节）。 |
| `odm/bin/tee-supplicant` | 68656 | `afeb3881659771428692b259c64249c573370b83bac90f06007e2a278a9ffb62` | `NEEDED` 含 libteecli.so/libsi/libQSEEComAPI/vendor.qti.qvirt；直接对 `/dev/teepriv%zu` 执行 TEE_IOC_SUPPL_RECV/SEND 等（见第 3 节）。 |
| `odm/lib64/vendor.xiaomi.hardware.otrpagent@2.0-impl.so` | 283208 | `6b76d7e1e2d31042923e735c4695e418609ae64ba37cce5cf21de13724dc8229` | `NEEDED` 含 libteecli.so/libQSEEComAPI/libion；strings 含 `TUIExtHandler`、`TUIManager::getTUI`、`TUIManager::isSupportTUI`、`TUIManager::TUIVersion`、`MITEEOTrP`、`MITEE_openSession`、`MITEE_invoke`、`MITEE_closeSession`、`can not find tui ta`、`tui is not support`、`turn tui fail, tuiOn:`。objdump 中无直接 ioctl 调用（只有 ioctl 的 PLT 符号），实际经 TEEC API 访问。 |
| `odm/bin/vendor.xiaomi.hardware.otrpagent@2.0-service` | 51928 | `40850ad07895d8828aa61b12e25589139a08344189be794a418e3c39fffe8205` | otrpagent 服务可执行文件；`odm/etc/init/vendor.xiaomi.hardware.otrpagent@2.0-service.rc` 启动。 |
| `odm/lib64/libmiface.so` | 339096 | `5e82a23496247968ae5a71fe6f33cf945322902a1eeb477b1f2bd8ba947eb727` | `NEEDED` 含 libteecli.so；人脸 HAL 客户端库。 |
| `odm/bin/hw/mifaced` | 51304 | `afc465cc6a66c0aec9d9073d40ee890d15cc7ee178d88c4c9d3610bc38dfec0d` | 仅 `odm/bin/hw/mifaced` 存在；`vendor/bin/hw/mifaced` 缺失。 |
| `odm/lib64/libmisecmedia.so` | 101528 | `2802cd786628d60ab5e4eea91e8e88c7cd5d90fb4394d47417835024515506ab` | `NEEDED` 含 libteecli.so；`misecmedia` 服务库。 |
| `odm/bin/misecmedia` | 52088 | `d3fa4ecf14f9026b23afe6550118cd739504be8272c45fbf51672cbd9d0c89f7` | AIDL 服务 `vendor.xiaomi.hardware.misecmedia.IMiSecMediaService/default`。 |
| `odm/lib64/libmseccam.so` | 85024 | `5bc2affbc1a6280dd00dee3f73a518a4f74c8dd725bfc0e8a6f7b538fcf5b59d` | `NEEDED` 含 libteecli.so；受保护相机 HAL 库。 |
| `odm/bin/mseccam` | 52080 | `97773ef56c64dab000cf65cd9df64afd14440ebc4d96f41b72c8700c9e731c1a` | AIDL 服务 `vendor.xiaomi.hardware.seccam.IMiSecCam/default`，rc 中 oneshot。 |
| `odm/bin/mitee_info` | 51304 | `f4a54118391791494f608b092165007e01e99939f74d0a7915732f84ca79ff8d` | strings 含 TEEC API 与 `Mitee_INFO starting.../ending...`；未见直接 ioctl 调用。 |
| `odm/bin/mitee_shell` | 51392 | `29d9c75d81aa911383b1c8f738676d6ff51bf903af40ba85bfd873603165b431` | strings 含 `TEEShell`、`mitee:/%s`、`init tee shell success`、`mitee transact error`，使用 TEEC API。 |
| `odm/bin/miteelog` | 51392 | `102d1f1e143bfdfa626176eb676563a495401c0e786c54a2acd948f95217a2db` | 路径字符串为 `/data/vendor/mitee/mitee.log`、`/data/vendor/mitee/last_mitee.log`、`/proc/mitee_log`、`/proc/mitee_log_key`。 |

TA 文件（`/odm/mitee/ta/`，均为 TA ELF/数据文件，未做内部解析）：

| 文件 | 大小 (B) |
| --- | --- |
| `655a4b46-cd77-11ea-aafbf382a6988e7b.ta` | 813776 |
| `66147267-5b44-4aa3-bd734138c7fab03a.ta` | 635288 |
| `a13339be-7082-4d2d-bf83a53e4687a635.ta` | 721808 |
| `a3ba6512-6e0e-4065-93165e4a7d04ca08.ta` | 19610168 |

缺失/其它：

- `vendor.xiaomi.hardware.mitrustedui-service`（SELinux 文件上下文 1423 行给出 `/odm/bin/vendor.xiaomi.hardware.mitrustedui-service`，但该文件不在解包内）。
- QTI 自带的 TrustedUI 栈另有 `vendor/lib64/libTrustedUIAIDL.so`、`vendor/lib64/vendor.qti.hardware.trustedui-V1-ndk.so`、`vendor/lib64/libloadtrusteduiapp.so`、`vendor/lib64/vendor.qti.hardware.trustedui@1.0.so`，以及 `vendor/etc/init/trusteduilistener.rc`、`vendor/etc/init/vendor.qti.hardware.trustedui-aidl-service-qti.rc`；其 service 上下文与小米 `mitrustedui` 不同，不应混同。
- `odm/etc/init/vendor.xiaomi.hardware.otrpagent@2.0-service.rc`：`on post-fs-data` 创建 `/data/vendor/otrp 0700 system system`；service 以 `class hal`、`group system drmrpc` 运行。

## 2. libteecli 的 ioctl 证据

### 2.1 PLT/GOT 校验

- `readelf -rW odm/lib64/libteecli.so | grep -w ioctl`：`0000000000008228 R_AARCH64_JUMP_SLOT ioctl@LIBC`；即 GOT 项 0x8228 对应 `ioctl`。
- `libteecli.disasm.txt` 中 `0x54e0 <ioctl@plt>`：`adrp x16,0x8000; ldr x17,[x16,#0x228] → 0x8228; add x16,x16,#0x228; br x17`；`bl 0x54e0` 即调用 ioctl。
- 所有下列调用地址均以该 PLT 为准。

### 2.2 调用点与命令字

| TEE 命令 | 用户 API / 位置 | 命令装载地址 | `bl 0x54e0` 地址 | cmd 值 | cmd 的 `_IOC_SIZE` | UAPI 定义 | 内核 `tee_ioctl` 分支 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| VERSION | `TEEC_InitializeContext`（0x4020 起） | 0x40f0-0x40fc | 0x4100 | `0x800ca400` | 12 | `tee.h:87` | decomp 7385（`-0x7ff35c00`），支持 |
| SHM_ALLOC | `TEEC_RegisterSharedMemory`（0x4d38 分支）/ `TEEC_AllocateSharedMemory`（两处） | 0x4d38-0x4d40、0x4f1c-0x4f28、0x4f4c-0x4f58 | 0x4d48、0x4f30、0x4f5c | `0xc010a401` | 16 | `tee.h:117` | decomp 7829（`-0x3fef5bff`），支持 |
| OPEN_SESSION | `TEEC_OpenSession` | 0x43c4-0x43cc | 0x43d0 | `0x8010a402` | 16（`tee_ioctl_buf_data`） | `tee.h:253` | decomp 7424（`-0x7fef5bfe`），支持 |
| INVOKE | `TEEC_InvokeCommand` | 0x4ab8-0x4ac0 | 0x4ac8 | `0x8010a403` | 16（`tee_ioctl_buf_data`） | `tee.h:283` | decomp 7556（`-0x7fef5bfd`），支持 |
| CANCEL | `TEEC_RequestCancellation` | 0x4c20-0x4c28 | 0x4c38 | `0x8008a404` | 8 | `tee.h:299` | decomp 7384（`-0x7ff75bfc`），支持 |
| CLOSE_SESSION | `TEEC_CloseSession` | 0x4948-0x4954 | 0x495c | `0x8004a405` | 4 | `tee.h:313` | decomp 7365（`-0x7ffb5bfb`），支持 |
| SHM_REGISTER | `TEEC_RegisterSharedMemory` | 0x4d04-0x4d0c | 0x4d18 | `0xc018a409` | 24 | `tee.h:389` | decomp 7879（`-0x3fe75bf7`），支持 |
| SHM_REGISTER_FD（库内调用） | `TEEC_RegisterSharedMemoryFileDescriptor` | 0x4e3c-0x4e48 | 0x4e50 | `0xc018a408` | 24 | UAPI 中无此宏 | **未找到**：内核 `tee_ioctl` 无此分支，UAPI `tee.h` 无 `TEE_IOC_SHM_REGISTER_FD` |

- 命令值的反汇编证据（选摘）：0x40f0 `mov w1,#0xa400` + 0x40fc `movk w1,#0x800c,lsl#16`；0x43c4 `#0xa402` + 0x43cc `#0x8010`；0x4948 `#0xa405` + 0x4954 `#0x8004`；0x4ab8 `#0xa403` + 0x4ac0 `#0x8010`；0x4c20 `#0xa404` + 0x4c28 `#0x8008`；0x4d04 `#0xa409` + 0x4d0c `#0xc018`；0x4d38 `#0xa401` + 0x4d40 `#0xc010`；0x4e3c `#0xa408` + 0x4e48 `#0xc018`。
- open/name 校验：`TEEC_InitializeContext` 循环尝试 `/dev/tee%zu`（字符串可见，下标 0..9），O_RDWR 打开后发 `TEE_IOC_VERSION` 并检查实现名 `optee-tz`；字符串 `TEE_IOC_* failed` 与该流程对应。
- 对 `0xc018a408`：`grep -nE 'c018a408|-0x3fe75bf8' mitee_dlkm.decomp.c` 无命中；它只在 libteecli 的 `TEEC_RegisterSharedMemoryFileDescriptor` 路径出现。 /* UNVERIFIED: TEE_IOC_SHM_REGISTER_FD（0xc018a408）是否被内核以其它路径兼容、以及该用户 API 是否在运行时实际被调用，未确认 */

### 2.3 内核 `tee_ioctl` 支持集合（交叉核对）

`mitee_dlkm.decomp.c` 的 `tee_ioctl`（7327 起）中识别出的 TEE_IOC 命令：0x800ca400（7385 行）、0x8010a402（7424）、0x8010a403（7556）、0x8010a406（7647）、0x8010a407（7739）、0xc010a401（7829）、0xc018a409（7879）、0x8008a404（7384）、0x8004a405（7365）。与用户侧对比：libteecli 中出现的不同命令字共 8 个（7 个标准 UAPI 命令 + `0xc018a408`，其中 `SHM_ALLOC` 有 3 个调用点），`tee-supplicant` 另用 `SUPPL_RECV`/`SUPPL_SEND` 两个；用户侧合计 10 个不同命令字，内核覆盖其中 9 个（7 个标准 TEE 命令 + 2 个 SUPPL 命令），唯一不在内核支持集合内的是 `0xc018a408`。

## 3. tee-supplicant 的 ioctl 证据

### 3.1 PLT/GOT 的陷阱

- `readelf -rW odm/bin/tee-supplicant | grep -w ioctl`：`0xc3d0 R_AARCH64_JUMP_SLOT ioctl@LIBC`。
- `objdump` 在 0xa0d0 处标了 `<ioctl@plt>`，但该桩实际 `ldr x17,[x16,#0x3b8]`（页 0xc000 + 0x3b8 = GOT 0xc3b8），而 readelf 显示 0xc3b8 是 `QSEECom_start_app`，不是 ioctl。
- 真正访问 GOT 0xc3d0 的桩是 **0xa118**：`adrp x16,0xc000; ldr x17,[x16,#0x3d0]; add x16,x16,#0x3d0; br x17`。因此下文中对 `bl 0xa118` 的调用才是 TEE ioctl；objdump 的 `vsnprintf@plt+0x8` 标签同样不可信。

### 3.2 TEE 相关调用

| TEE 命令 | cmd 值 | 命令装载地址 | `bl 0xa118` 地址 | 说明 |
| --- | --- | --- | --- | --- |
| VERSION | `0x800ca400` | 0x5d08-0x5d14、0x5db0-0x5dbc | 0x5d18、0x5dc0 | 两处初始化检查 |
| SUPPL_RECV | `0x8010a406` | 0x6014-0x6020 | 0x6028 | 与内核 decomp 7647 对应 |
| SHM_ALLOC | `0xc010a401` | 0x62e8-0x62f4 | 0x62fc | 与内核 decomp 7829 对应 |
| SHM_REGISTER | `0xc018a409` | 0x6524-0x6530 | 0x6538 | 与内核 decomp 7879 对应 |
| SUPPL_SEND | `0x8010a407` | 0x5fd4/0x5fdc 将 w26 设为 `0x8010a406`；0x67c0 `add w1,w26,#1` | 0x67d0 | 与内核 decomp 7739 对应 |

说明：0xa118 的其他调用点使用 `0xb201`、`0x4010b241`、`0x8010b242`、`0xb243`、`0xb240`、`0xb280` 等非 TEE magic 命令，属于 QSEECom/厂商 ioctl，不计入 TEE_IOC。

字符串与动态依赖：`/dev/teepriv%zu`、`/dev/ufs-bsg0`、`/dev/qgunyah`、`/dev/0:0:0:49476`、`/dev/tms_ese`；`readelf -d` 的 NEEDED 含 libteecli.so。 `tee-supplicant.rc` 见第 5 节。

## 4. TUI：内核命令、字符设备节点与用户态缺口

### 4.1 设备与 fops

- `mitee_tui_init`（`mitee_dlkm.decomp.c` 9583 起）分配两个字符设备：`mitee-tui`（9601-9609）与 `mitee-tui-supp`（9611-9621）；两者都以 `tui_fops` `cdev_init`（9603、9616）。
- `.ko` 符号表：`tui_fops` 在 `.rodata` 偏移 0x2e48、`tui_ioctl` 在 `.text` 偏移 0xc36c。`readelf -rW` 显示 `.rodata` 的 0x2e90 与 0x2e98 两个绝对指针重定位都指向 `.text+0xc36c`（即 `tui_ioctl`）；在 arm64 `struct file_operations` 布局中对应 `unlocked_ioctl` 与 `compat_ioctl`。因此两个 TUI 设备挂的是同一个 `tui_fops`，其 ioctl 回调是 `tui_ioctl`，且 32 位兼容路径同用该函数。

### 4.2 `tui_ioctl` 命令（decomp 9704-9789）

入口先检查 `(cmd & 0xff00) == 0x7400`，否则返回 `-0x16`；支持的完整命令值只有 0x7401..0x7408：

| cmd | 内核动作 | decomp 行 | 用户态证据 |
| --- | --- | --- | --- |
| `0x7401` | switch 分支 `break`，返回 0（无实际操作） | 9741-9742 | 无 |
| `0x7402` | `copy_to_user` 4 字节 `g_user_cmd_0` | 9743-9749 | 无 |
| `0x7403` | `copy_from_user` 16 字节（局部缓冲先清零）→ `tui_send_response` | 9724-9737 | 无 |
| `0x7404` | 仅打印 `tui-free tui buffer`，返回 0 | 9754-9756 | 无 |
| `0x7405` | token 检查；若 token 为 0/0xffffffff 则调用 `mitee_smc_notify_connect(0,0xa0b0c0d)`；随后 `mitee_smc_notify_signal(0,token,0xc)` | 9757-9768 | 无 |
| `0x7406` | `mitee_rpc_register_callback(1,3,tui_process_tuisvc_callback)` | 9769-9773 | 无 |
| `0x7407` | `tui_ioctl_tui_shm_alloc(arg)` | 9774-9776 | 无 |
| `0x7408` | `tui_ioctl_tui_shm_free(arg)` | 9777-9778 | 无 |

`tui_ioctl` 是 mitee_dlkm 中唯一的 TUI 字符设备 ioctl 实现，且同时供两个设备使用（见 4.1）。两个设备的权限/归属只由内核创建，解包中的 init rc/ueventd 没有相应的 chmod/chown 记录（见第 5 节）。

### 4.3 用户态证据

- 解包中不存在 `/odm/bin/vendor.xiaomi.hardware.mitrustedui-service`；在 `odm`/`vendor` 中按名称搜索也未发现 `mitrustedui` 实现文件（QTI 的 trustedui 栈除外）。SELinux 与 service_contexts 只有服务名与域名声明（`vendor_service_contexts:171-172`；`hal_mitrustedui_default` 被允许访问 `mitee_client_device` 与 `mitee_tui_device`）。
- 在已扫描的库/可执行文件中未发现 `/dev/mitee-tui`、`/dev/mitee-tui-supp` 或 `/dev/mitee` 的字符串，也没有发现 TUI ioctl 0x740x 的用户态调用证据。OTRP agent 虽然含 `TUIManager`/`TUIExtHandler`/`MITEE_openSession` 等符号，但 objdump 显示它没有直接的 ioctl 调用，走 TEEC API（需要 TUI TA/后端支持）。
- 因此内核虽然实现了 0x7401..0x7408，用户态实际由哪个进程调用、调用参数结构、是否通过 TEEC 转调，都无法从当前解包确认。 /* UNVERIFIED: mitrustedui-service 缺失，无法确认 TUI 设备由哪个用户态 HAL 访问、实际使用哪些 0x740x 命令，以及 OTRP/TUI API 与内核 TUI ioctl 之间的调用路径 */
- 两个节点 `/dev/mitee-tui` 与 `/dev/mitee-tui-supp` 的默认 selinux context 已有定义（`vendor_file_contexts:1151、1218` → `mitee_tui_device`），但模式/属主与默认 devtmpfs 权限的最终结果未在解包中给出。 /* UNVERIFIED: /dev/mitee-tui 与 /dev/mitee-tui-supp 的 mode/owner 未在 init rc、ueventd 或根 init.rc 中找到，运行时权限未知 */

## 5. 权限、init rc、SELinux、ueventd 与 sysfs 证据

### 5.1 tee-supplicant.rc（`odm/etc/init/tee-supplicant.rc`）

```text
service tee-supplicant /odm/bin/tee-supplicant
    class core
    user root
    group system secure_element nfc drmrpc
    capabilities SYS_RAWIO
    disabled
on fs
    chmod 0660 /dev/0:0:0:49476
    chmod 0666 /dev/kmsg
    mkdir /mnt/vendor/persist/mitee 0775 root system
    mkdir /mnt/vendor/persist/mitee/data 0775 root system
on firmware_mounts_complete
    chmod 0660 /dev/tee0
    chmod 0660 /dev/teepriv0
    chown system system /dev/tee0
    chown system system /dev/teepriv0
    start tee-supplicant
    setprop vendor.teefs_state ready
```

以上为文件 2-27 行的关键行（原文行号：service 2-7，on fs 9-18，on firmware_mounts_complete 21-27）。结论：`/dev/tee0`、`/dev/teepriv0` 为 `0660 system:system`，tee-supplicant 在固件挂载完成后以 root（SYS_RAWIO）启动；`/mnt/vendor/persist/mitee` 与 `.../data` 为 `0775 root:system`。

### 5.2 其它 init rc

| 文件 | 触发/内容 | 行号 |
| --- | --- | --- |
| `odm/etc/init/miteelog.rc` | `on property:sys.boot_completed=1 && property:vendor.mitee_vm.boot_completed=1` 启动 `miteelog`；service 属 system:system、disabled；`on post-fs-data` 创建 `/data/vendor/mitee` 与 `/data/vendor/thh`，均为 0755 system:system | 1-17 |
| `odm/etc/init/miface_start_wait_mitee_boot_completed.rc` | 条件 `ro.vendor.miface.started=true && sys.boot_completed=1 && vendor.mitee_vm.boot_completed=1`，启动 `odm.miface` 与 `vendor.miface` | 1-3 |
| `odm/etc/init/miface.rc` | `/data/vendor/face 775 system system`；`odm.miface`（`/odm/bin/hw/mifaced`）与 `vendor.miface`（`/vendor/bin/hw/mifaced`）；`vendor.miface` 的二进制在解包中缺失 | 2-15 |
| `odm/etc/init/mseccam.rc` | 条件 `vendor.mseccam.auto.start=true && sys.boot_completed=1 && vendor.mitee_vm.boot_completed=1`；`vendor.mseccam /odm/bin/mseccam`，AIDL `IMiSecCam/default`，oneshot | 1-10 |
| `odm/etc/init/misecmedia.rc` | 条件 `sys.boot_completed=1 && vendor.mitee_vm.boot_completed=1`；`vendor.misecmedia /odm/bin/misecmedia`，AIDL `IMiSecMediaService/default`，oneshot | 1-10 |
| `odm/etc/init/vendor.xiaomi.hardware.otrpagent@2.0-service.rc` | `/data/vendor/otrp 0700 system system`；service `/odm/bin/vendor.xiaomi.hardware.otrpagent@2.0-service`，class hal，group system drmrpc | 1-5 |
| `vendor/etc/init/vendor.xiaomi.hardware.micharge-service.rc` | 大量 `/sys/class/xm_power` 与 `/sys/class/usb_enhance` 路径的 chown/chmod；service `micharge-hal /vendor/bin/hw/vendor.xiaomi.hardware.micharge-service`，AIDL `IMiCharge/default` | 1-218 |

说明：miteelog、miface、mseccam、misecmedia 的启动都依赖属性 `vendor.mitee_vm.boot_completed=1`；该属性由谁设置，本次未在 rc 中找到 setprop，推测来自 mitee/VM 初始化流程，但无静态证据。 /* UNVERIFIED: vendor.mitee_vm.boot_completed、ro.vendor.miface.started、vendor.mseccam.auto.start 等启动条件属性的设置者，以及 vendor.teefs_state、ro.boot.tee_type、ro.vendor.mitee_support、vendor.mitee_vm.rpmb_state 的运行时消费者，均未在解包 rc/二进制中完整确认 */

### 5.3 SELinux 文件上下文与属性上下文

`vendor/etc/selinux/vendor_file_contexts`：

| 行号 | 路径 | context |
| --- | --- | --- |
| 114 | `/(odm\|vendor/odm\|system/vendor)/bin/miteelog` | `tee_exec` |
| 603 | `/data/vendor/tui(/.*)?` | `vendor_tui_data_file` |
| 654 | `/data/vendor/mitee(/.*)?` | `mitee_data_file` |
| 778 | `/mnt/vendor/persist/mitee/data(/.*)?` | `mitee_sfs_file` |
| 1092 | `/dev/tee0` | `mitee_client_device` |
| 1138 | `/dev/teepriv0` | `mitee_client_device` |
| 1151 | `/dev/mitee-tui` | `mitee_tui_device` |
| 1218 | `/dev/mitee-tui-supp` | `mitee_tui_device` |
| 1423 | `/odm/bin/vendor.xiaomi.hardware.mitrustedui-service` | `hal_mitrustedui_default_exec`（文件不存在） |

`vendor/etc/selinux/vendor_property_contexts`（1092-1096 行）：`vendor.teefs_state`、`ro.boot.tee_type`、`ro.vendor.mitee_support`、`vendor.mitee_vm.boot_completed`、`vendor.mitee_vm.rpmb_state` 均映射到 `vendor_mitee_prop`。

### 5.4 SELinux allow（`vendor_sepolicy.cil` 与 `odm/etc/selinux/odm_sepolicy.cil`）

| 对象 | 允许访问的域 |
| --- | --- |
| `mitee_client_device` | `hal_otrpagent_default`（odm_sepolicy）、`hal_miface_default`、`hal_misecmedia_default`、`hal_mitrustedui_default`、`hal_miweaver_default`、`hal_mseccam_default`、`tee_202404` |
| `mitee_tui_device` | `hal_mitrustedui_default` |
| `mitee_data_file` | `hal_dumpstate_impl`、`hal_misys_vendor_default`、`tee_202404` |
| `mitee_sfs_file` | `tee_202404`、`vendor_init_202404` |

上述 allow 的权限集合（以设备为例）为 `chr_file (ioctl read write getattr lock append map open watch watch_reads)` 等；与 SELinux `vendor_file_contexts` 中的设备标签配合使用。`hal_mitrustedui_default` 虽有 allow，但对应可执行文件不在解包中。

### 5.5 ueventd 与设备节点权限

- `vendor/etc/ueventd.rc` 与 `odm/etc/ueventd.rc` 中搜索 `tee|mitee|tui` 无命中；因此没有针对 `/dev/mitee-tui`、`/dev/mitee-tui-supp` 的 ueventd 规则。
- 解包中没有根目录 `init.rc`，因此无法检查全局 `on early-boot/post-fs` 的设备权限规则；这两个 TUI 设备的 mode/owner 只能由内核 devtmpfs 默认或缺失的 rc 决定，本报告标注为未知（见第 4.3 节）。
- `/dev/tee0`、`/dev/teepriv0` 的权限由 `tee-supplicant.rc` 明确设置；`/dev/0:0:0:49476` 的 chmod 0660 见 5.1，但未在已扫描二进制中确认其用途。
- 在已扫描的库/可执行文件中未找到 `/dev/mitee`、`/dev/tui`、`/dev/mca`、`/dev/mi_pps` 字符串；TUI 设备路径只在 SELinux file contexts 中出现。`/dev/teepriv%zu` 仅出现在 `tee-supplicant`，`/dev/tee%zu` 出现在 `libteecli`。MiTEE 的 TEE 设备路径由 OP-TEE/TEE 驱动创建，不是 `/dev/mitee`。

### 5.6 mca 充电 sysfs（`vendor/etc/init/vendor.xiaomi.hardware.micharge-service.rc`）

- 文件共 218 行。第 2-4 行在 `on post-fs-data` 中对 `/sys/class/xm_power/charger/wls_rev_charge/reverse_chg_mode`、`/sys/class/xm_power/wireless_master/bt_state`、`/sys/class/xm_power/wireless_master/rx_cr` 做 `chown system system`。
- 第 6 行 `on property:dev.bootcomplete=1` 之后共约 190 条 sysfs 路径操作，全部为 `/sys/class/xm_power/...` 或 `/sys/class/usb_enhance/...`；多数是 `chown system system`，并在 136-138、171-212 等行做 `chmod 0660` 或 `0440`。
- 路径类别包括：`charger/{charge_interface,smart_charge,charger_partition,charger_thermal,quick_charge,wls_rev_charge,wls_basic_charge,charger_common}`、`typec/{cc_toggle,otg_ui_support,cid_status,strategy_pd_auth/adapter_id,super_speed,has_dp,apdo_max}`、`fg_master`/`fg_slave`/`fuelgauge/strategy_fg`、`hw_monitor/{lpd,connector,pwm_fan}`、`wireless_master`、`cp_master/pogo_connect`、`usb_enhance/usb_enhance`。
- 例：`chmod 0440 /sys/class/xm_power/typec/otg_ui_support`（204 行）、`chmod 0440 /sys/class/xm_power/typec/cid_status`（205 行）、`chmod 0440 /sys/class/xm_power/fuelgauge/strategy_fg/clear_cycle_flag`（181 行）、`chmod 0660 /sys/class/xm_power/charger/smart_charge/smart_chg`（208 行）。
- 服务定义在第 214-218 行：`service micharge-hal /vendor/bin/hw/vendor.xiaomi.hardware.micharge-service`，`interface aidl vendor.xiaomi.hardware.micharge.IMiCharge/default`，class hal、user system、group system。**该二进制在解包中不存在**（`vendor/bin` 为空）。

## 6. 充电配置、固件与模块交叉核对

| 文件 | 大小 (B) | 检查结果 |
| --- | --- | --- |
| `/odm/etc/charger/BAA_config_annibale.json` | 80480 | 文本以 `BAA_ENC:` 开头（编码/密文，ASCII）；未解码。 |
| `/odm/etc/charger/BAA_config_common.json` | 2804 | 同上，以 `BAA_ENC:` 开头。 |
| `/odm/etc/thermal-charge.conf` | 4016 | `file` 判定为 `data`，不是可解析文本；未解码。 |
| `/odm/etc/thermal-gl-charge.conf` | 4144 | `file` 判定为 `data`；未解码。 |
| `/vendor/etc/charger/charger_fstab.xiaomi` | 256 | 仅含 persist 挂载相关 fstab；存在。 |
| `/vendor/etc/charger/charger_fstab.qti` | - | 不存在（`ls` 报 No such file）。 |
| `/vendor/etc/charger_diag.cfg` | 224 | `data` 文件；未解码。 |
| `/vendor/etc/fw_dir.ueventd.qcom.rc` | 203 | ueventd 固件目录配置（203 B）。 |

说明：无法从这些文件确认其编码算法、是否由 `mca`/用户态充电服务读取，以及校验方式。 /* UNVERIFIED: BAA_config_*.json（BAA_ENC）、thermal-charge.conf、thermal-gl-charge.conf、charger_diag.cfg 的内容/字段与使用方未解码验证 */

内核模块与固件：

- `vendor_dlkm/lib/modules/` 中 `mca_*.ko` 共 48 个（`ls | grep -c '^mca_.*\.ko$'` = 48）；`sc8581_sy6541.ko`、`bq27z561.ko` 均在。`modules.load` 第 158 行加载 `sc8581_sy6541.ko`、第 159 行加载 `bq27z561.ko`、第 380/526 行加载 `mitee_dlkm.ko`。
- 未在 `vendor_dlkm`、`vendor`、`odm` 中找到 SC8581 或 BQ27Z561 的固件文件（仅 `sc8581_sy6541.ko`、`bq27z561.ko`）；也未找到独立的 mca dtbo/参数文本文件。
- `mca_adsp_glink.ko`、`mca_pd_auth.ko`、`qcom_adsp_pd_protocol.ko`、`mca_qcom_subpmic_proxy.ko` 的 modinfo/strings 证据见 `cp_nodes.md` 与 `pmic_glink_nodes.md`。
- 由于 `/vendor/bin` 为空，`/vendor/bin/hw/vendor.xiaomi.hardware.micharge-service`（rc 指向）也无法检查；因此 mca 充电的用户态 HAL 只能看到 rc 与 sysfs 权限配置，无法验证 HAL 实现。 /* UNVERIFIED: 由于 vendor/bin 为空，micharge HAL 二进制缺失，mca 充电用户态与内核/sysfs 的交互实现无法检查 */

## 7. 主要结论

1. 用户态进入 MITEE/TEE 的统一入口是 `/odm/lib64/libteecli.so`（TEEC API）；它和 `/odm/bin/tee-supplicant` 是解包中仅有的直接执行 TEE_IOC ioctl 的二进制。其余组件（otrpagent、miface、mseccam、misecmedia、mitee_info、mitee_shell 等）通过 libteecli 的 TEEC 接口或依赖库间接访问。
2. libteecli 使用 8 类 TEE_IOC 命令：VERSION、SHM_ALLOC、OPEN_SESSION、INVOKE、CANCEL、CLOSE_SESSION、SHM_REGISTER、以及 UAPI 中不存在的 `0xc018a408`；内核 tee_ioctl 支持除最后一项之外的所有命令。tee-supplicant 使用 VERSION、SUPPL_RECV、SUPPL_SEND、SHM_ALLOC、SHM_REGISTER，均被内核支持。
3. 内核 TUI 侧已实现 `/dev/mitee-tui`、`/dev/mitee-tui-supp`（共享 `tui_fops`，`tui_ioctl` 同时作为 unlocked_ioctl/compat_ioctl），支持 0x7401..0x7408；但解包中 `mitrustedui-service` 缺失，无法确认用户态调用及设备权限。
4. 权限证据：`/dev/tee0`、`/dev/teepriv0` 由 tee-supplicant.rc 设为 0660 system:system；TUI 节点只有 SELinux 类型（`mitee_tui_device`）与 allow（`hal_mitrustedui_default`），没有 init/ueventd 的 mode/owner 记录；根 `init.rc` 不在解包中。
5. 充电侧 ROM 中存在完整的内核模块（48 个 mca_*.ko、sc8581_sy6541.ko、bq27z561.ko）与 `micharge` rc/sysfs 权限配置，但 `/vendor/bin` 为空、BAA/thermal 配置为不可读编码，无法验证用户态 HAL 与参数内容。

## 8. UNVERIFIED 汇总

1. /* UNVERIFIED: 上述额外目录的全量字符串扫描未成功（grep 退出码 2、无输出），不能断言其中不存在其它 MITEE/TUI 客户端或 ioctl 常量 */
2. /* UNVERIFIED: TEE_IOC_SHM_REGISTER_FD（0xc018a408）是否被内核以其它路径兼容、以及该用户 API 是否在运行时实际被调用，未确认 */
3. /* UNVERIFIED: mitrustedui-service 缺失，无法确认 TUI 设备由哪个用户态 HAL 访问、实际使用哪些 0x740x 命令，以及 OTRP/TUI API 与内核 TUI ioctl 之间的调用路径 */
4. /* UNVERIFIED: /dev/mitee-tui 与 /dev/mitee-tui-supp 的 mode/owner 未在 init rc、ueventd 或根 init.rc 中找到，运行时权限未知 */
5. /* UNVERIFIED: vendor.mitee_vm.boot_completed、ro.vendor.miface.started、vendor.mseccam.auto.start 等启动条件属性的设置者，以及 vendor.teefs_state、ro.boot.tee_type、ro.vendor.mitee_support、vendor.mitee_vm.rpmb_state 的运行时消费者，均未在解包 rc/二进制中完整确认 */
6. /* UNVERIFIED: BAA_config_*.json（BAA_ENC）、thermal-charge.conf、thermal-gl-charge.conf、charger_diag.cfg 的内容/字段与使用方未解码验证 */
7. /* UNVERIFIED: 由于 vendor/bin 为空，micharge HAL 二进制缺失，mca 充电用户态与内核/sysfs 的交互实现无法检查 */
8. /* UNVERIFIED: 各用户态 HAL 与 TEE TA/UUID 的运行时对应关系（含 otrpagent、miface、mseccam、misecmedia）未通过运行日志/抓包确认 */
9. /* UNVERIFIED: libteecli/tee-supplicant 支持多个索引（tee0..tee9/teepriv0..），但解包 rc 只对 /dev/tee0 与 /dev/teepriv0 设置了 0660 system:system，其它索引的设备权限未知 */

正文中可能还有同类 UNVERIFIED 标记用于就地说明；实际计数以 `grep -c 'UNVERIFIED'` 为准。
