# Redmi K90（annibale / SM8750）闭源驱动逆向与 clean-room 重写总结

- 工作范围：/home/kokomi/projects/k90kernel/re_drivers/（本文所有内容仅依据该目录内已有的反编译产物、DT/HAL 解包文档与开源参考；未改动源数据，未调用 Bazel）。
- 目标模块：mitee_dlkm.ko（182 函数）、mca_adsp_glink.ko（13）、qcom_adsp_pd_protocol.ko（44）、mca_pd_auth.ko（8）、sc8581_sy6541.ko（108）。
- 目标内核：android17-6.18/common（6.18.39）+ soc-repo；编译工具：prebuilt clang 22.0.2（r596125）。
- 约束执行情况：寄存器/位掩码/ioctl 偏移均只写反汇编/DT/头文件可证实的值，不确定处写 UNVERIFIED 并集中汇总；MiPPS/电荷泵默认 read_only_mode=1、enable_charge_pump=0、max_ibat_ma=2000；`read_only_mode=1` 下 probe 严格零 I2C 写、零 NLPM GPIO，普通运行时写 API 返回 -EPERM；只有 `read_only_mode=0` 才执行保护编程/回读 OVP/OCP/OTP，remove/shutdown 的 safe_off 也只在 `read_only_mode=0` 时执行。唯一显式例外是 `mipps_cp_force_safe_off()` 紧急接口（会写芯片并在需要时按需申请/拉低 NLPM）。未运行 Ghidra（使用已落盘产物），未调用内核 Bazel，未提升 sandbox。
- **2026-12-17 P0 收口 / 五轮复审整改**：已按 `AUDIT_MITEE_MIPPS_618.md` 修复 12 个 P0 + 2 个紧耦合 P1；首轮复审后修复 R-P0-01、R-P1-01、R-P1-02；第二轮复审后改为 ctx 引用计数 + fd 持有初始 SHM 引用，关闭 R-P0-01/R-P0-02。第三轮复审结论为 **No-Go、A1 未清零**，指出 **R-P1-04（M-P1-05 RUNNING 伪造握手）** 与 **R-P1-05（S-P1-10 PD remove/sysfs 锁序死锁）**；第四轮修复这两个阻断项并补充回归；第四轮复审进一步发现 **R-P1-06（down reclaim 失败保留 handle 后，up 的 state 0 早退跳过了 stale queue/static cleanup）**，第五轮已补修并新增回归。**A1 整体是否清零仍待 Lead 复审**；**A2 2 项（TUI、secmem）仅做安全降级，完整功能标记 BLOCKED**：`mitee_tui_init()` 返回 `-EOPNOTSUPP`、不创建 `/dev/mitee-tui*`，0x5a 与 supp SHM type0 返回 `0xffff000a`，不借出内存。第五轮离线单测为 **3995 checks（普通 + ASAN，9 个测试可执行文件）**，编译同时区分 stub 配置与目标配置宏；目标内核真实链接/符号闭包仍未验证。当前状态以 `FIX_MITEE_MIPPS_P0_REPORT.md` 为准；最终验收仍待 Lead 复审，本总结不自行宣布通过或可上机。

## 0. 结论摘要

1. 5 个 .ko 的**函数级**反编译分析覆盖率为 100%（182/182、13/13、44/44、8/8、108/108）；行为细节与固件侧语义仍有大量 UNVERIFIED，已在 mitee/SPEC.md §10、mipps/SPEC.md §6 与附录 A §11、dt 文档 §5/§8、HAL_CROSSCHECK.md §8 集中列出。
2. 产出两套 6.18 clean-room C 源码：
   - MiTEE：mitee/src/（7 个 .c、1 个 .h、Kbuild，约 4800 行），实现 11 个 legacy TEE UAPI 结构体与 9 个 ioctl、/dev/tee0、/dev/teepriv0、/proc/mitee_log*、1 个 sysfs 属性（implementation_id）、3 个 GPL SMC 导出符号；TUI 源文件保留但默认禁用，不注册 `/dev/mitee-tui*`。
   - MiPPS/充电泵：mipps/src/（4 个 .c、3 个 .h、Kbuild/Makefile，约 5200 行），实现 mca_adsp_glink、qcom_adsp_pd_protocol、mca_pd_auth、sc8581_sy6541 四个模块的 6.18 重写。
3. 6.18 编译验证：`scripts/check_module.sh` 在 stub 配置与目标配置宏下均输出 ALL OK（第五轮日志在 `/tmp/k90_round5/`；历史日志在 `re_drivers/logs/` 未被覆盖）；但**只做了逐文件 clang -O2 -c**，未 modpost、未链接成 .ko、未签名、未在 6.18 内核加载。stub 配置下 Gunyah/PMIC-GLINK API 是 static inline stub，目标配置下仍有若干未定义符号不在两个 `Module.symvers` 中，真实链接属 I-04/未验证。
4. 必须明示的重大缺口（详见 §8）：
   - MiTEE 的 SHM 共享代码已补齐（U52）：TEE_IOC_SHM_REGISTER 与 vmalloc “mem” SHM 均构造多页 gh_sgl_desc、调用 ghd_rm_mem_share()、维护 handle→SGT 记录，并在释放时先发送 RPC cmd5 通知再 ghd_rm_mem_reclaim()；但 Gunyah 运行时行为与 TUI 字体仍未在真机验证。
   - TUI 已安全降级（M-P1-03），完整功能 BLOCKED：`mitee_tui_init()` 返回 `-EOPNOTSUPP`、不创建节点、不调用 SMC connect/signal；0x5a 统一返回 `0xffff000a`且不改参数。TUI 端到端仍不可用（U45/U46）。
   - RPC cmd 4（notification）、0x14（bench）、0x15（I2C）未内联实现，走 supp 路径（U49）。
   - memlog 无 notifier 链、无 minidump region、不 memset 共享区、读取格式与原厂不同（U47）。
   - pool/cmd10 与 memlog/cmd11 已改为首次 ioctl/读取时惰性初始化（互斥+1 s 节流重试）；TUI 整体禁用，不再在模块 init 或首次 ioctl 尝试 token（U53 的 TUI 分支随降级一并停用）。
5. MiPPS 的 TX 长度早期误判已更正：原厂 TX 总长 0x114 = 276 字节（20 字节头 + 256 字节 data 缓冲），调用数据最长 255 字节，完整发送 276 字节；**不存在 252 字节截断**。该条不再作为未决项，仅保留更正记录。
6. SIL 交叉校验（合成数据，非真机）：tests/mitee_uapi_spec.json 生成 check_mitee_abi.c（11 个结构体/9 个 ioctl 的 sizeof/offsetof/ioctl 常量），预置 clang 22.0.2 编译通过；tests/sc8581_golden_spec.json 与 sc8581_sim_trace.txt 经 verify_i2c_trace.py 得到 `VERDICT: PASS`（安全模式未置位 CHG_EN，15 项期望写序列全部匹配）。详见 §6.3。

## 1. 交付物清单

| 路径 | 内容 | 状态 |
|---|---|---|
| mitee/SPEC.md | MiTEE 逆向规格书（§0–§10，1889 行） | 已完成；§9 实现对照、§10 UNVERIFIED 汇总 |
| mitee/src/ | mitee_dlkm 重写源码：mitee_core.c、mitee_supp.c、mitee_ipc.c、mitee_tui.c、mitee_memlog.c、mitee_shm_rm.c、mitee_smc.c、mitee.h、Kbuild（原 include_compat 兼容头已按审计 §3.4 删除） | 逐文件 -O2 -c 通过；未链接 |
| mitee/decompiled/ | Ghidra 反编译/反汇编产物：mitee_dlkm.decomp.c（10350 行）等 | 只读证据 |
| mitee/meta/ | 函数表（182 项）、符号/重定位/字符串等 | 只读证据 |
| mipps/SPEC.md | MiPPS 规格书（1503 行，§0–§7 + 附录 A 含 SC-U/SC-H、108 函数覆盖率、安全缺口） | 已完成；SC-U01..29/SC-H1..10 已并入 |
| mipps/SPEC_sc8581_DRAFT.md | 电荷泵专项原稿（保留） | 已完成 |
| mipps/src/ | mipps_glink.c、mipps_pd_core.c、mipps_pd_sysfs.c、sc8581_sy6541.c、mipps_pd.h、mipps_internal.h、mipps_cp.h、Kbuild/Makefile | 逐文件 -O2 -c 通过；未链接 |
| mipps/decompiled/ | 4 个模块的 decomp.c/.disasm.txt/.rodata.txt/.data.txt | 只读证据 |
| mipps/meta/ | 函数/符号/重定位/字符串等元数据 | 只读证据 |
| dt/ | cp_nodes.md、pmic_glink_nodes.md、mitee_nodes.md 等 DT 分析 | 已完成 |
| HAL_CROSSCHECK.md | ROM 解包 HAL/rc/SELinux 交叉核对 | 已完成 |
| refs/ | 开源参考：refs/local/（196 文件）、refs/online/（15 文件） | 只读证据 |
| tests/ | mitee_uapi.h、mitee_uapi_spec.json、check_mitee_abi.c、sc8581_golden_spec.json、sc8581_sim_trace.txt；tests/ut/ 为宿主态内核 shim、mock 与九套自动化测试 | SIL 校验输入/生成物；非 Kbuild 构建产物 |
| logs/ | 第三轮历史日志（check_mipps.log、check_mitee.log、check_mitee_abi.log、check_sc8581_i2c_sil.log、ut.log、ut_asan.log、ut_asan_leak.log、symbol_check.log、patch_validation.log 与 obj_*）；**第五轮未覆盖** | 历史记录 |
| /tmp/k90_round5/ | 第五轮临时对象、测试二进制与编译/单测/ASAN/ABI/trace/符号/补丁校验日志 | 另行保留 |
| FIX_MITEE_MIPPS_P0_REPORT.md | 12 P0 + 2 P1、复审 4 项、第三轮 A1（含第四轮 R-P1-04/R-P1-05、第五轮 R-P1-06 修复）、A2 安全降级/BLOCKED、口径修正、验证命令与结果、残留 P1/集成项 | 已完成；待复审 |
| mitee_p0_fix.patch / mipps_p0_fix.patch | 第五轮重建的两套累计源码补丁（含复审整改、A1/A2、第四轮 R-P1-04/R-P1-05 与第五轮 R-P1-06；正向应用到重建基线后与当前源码 `diff -rq` 一致，当前源码反向 dry-run 通过；基线非独立原始快照，见报告 6.7） | 已完成 |
| SUMMARY.md | 本文件 | 最终总结 |

## 2. 五个 .ko 的反编译完整度

统计口径：以各模块函数表（STT_FUNC，mitee/meta 与 mipps/meta 下的 *.functions.sorted.txt）计数；函数级“已分析”指该函数在对应 SPEC 中有入口/行为描述或函数清单覆盖，不等于每条指令的语义都已确认。所有行为不确定项均以 UNVERIFIED 标注，不做猜测。

| 模块 | 函数数 | 函数级覆盖 | SPEC/证据 | 重写文件 | 备注 |
|---|---|---|---|---|---|
| mitee_dlkm.ko | 182 | 182/182（100%） | mitee/SPEC.md §0–§10；decomp 10350 行 | mitee/src/*（7 .c） | UAPI、IPC、memlog、TUI 全节；U01–U55 未验证项见 §7.1 |
| mca_adsp_glink.ko | 13 | 13/13（100%） | mipps/SPEC.md §2 | mipps/src/mipps_glink.c | pmic_glink 客户端；owner 0x8009 语义未确认 |
| qcom_adsp_pd_protocol.ko | 44 | 44/44（100%） | mipps/SPEC.md §3 | mipps/src/mipps_pd_core.c | 53 槽 pd ops；prop 读写/阈值/VDM 命令表 |
| mca_pd_auth.ko | 8 | 8/8（100%） | mipps/SPEC.md §4 | mipps/src/mipps_pd_sysfs.c | strategy_pd_auth sysfs、小米私有 VDM 握手 |
| sc8581_sy6541.ko | 108 | 108/108（100%） | mipps/SPEC.md §5 + 附录 A（§12 函数覆盖率 108/108） | mipps/src/sc8581_sy6541.c | 66 个 ops 包装 + 42 个生命周期/中断/PM/调试函数 |

- 覆盖完整度说明：
  - 函数入口/调用关系/主要常量已从反编译产物确认；数据流与寄存器级行为尽量逐条还原。
  - 未确认项主要是固件侧语义、硬件手册位义、子系统框架行为、用户态 HAL 调用方式、6.18 运行时行为，分别列入对应文档的 UNVERIFIED 清单，不使用臆测值。
  - 未对 5 个 .ko 做逐指令“形式化证明”；上述 100% 是函数级覆盖，不是路径级/分支级覆盖。
  - MiPPS 原厂缺陷另见 mipps/SPEC.md §7 与附录 A §14；MiTEE 原厂缺陷见 mitee/SPEC.md §6.14、§7.7、§8.6、§9.8。

## 3. MiTEE（mitee_dlkm）规格与实现摘要

### 3.1 TEE legacy UAPI 数量（精确）

- **结构体：11 个**
  1. version_data
  2. shm_alloc_data
  3. buf_data
  4. param
  5. open_session_arg
  6. invoke_arg
  7. cancel_arg
  8. close_session_arg
  9. shm_register_data
  10. supp_recv_arg
  11. supp_send_arg
- **ioctl：9 个**（未知 ioctl 返回 -EINVAL；无 TEE_IOC_SHM_REGISTER_FD，无 OBJECT_INVOKE）：

| # | 名称 | 编号 | 语义/对应结构 |
|---|---|---|---|
| 1 | TEE_IOC_VERSION | 0x800ca400 | version_data；impl_id=1、impl_caps=1；gen_caps：client=5、supp=3 |
| 2 | TEE_IOC_SHM_ALLOC | 0xc010a401 | shm_alloc_data；flags 低 32 位为 “mem”(0x6d656d) 走 vmalloc 路径（最终 0x14a），否则池路径（0x23）；返回 anon_inode fd |
| 3 | TEE_IOC_OPEN_SESSION | 0x8010a402 | open_session_arg；n>4 拒绝（原厂 fortify_panic） |
| 4 | TEE_IOC_INVOKE | 0x8010a403 | invoke_arg；n>6 拒绝 |
| 5 | TEE_IOC_CANCEL | 0x8008a404 | cancel_arg；固定返回 -EACCES |
| 6 | TEE_IOC_CLOSE_SESSION | 0x8004a405 | close_session_arg；忽略 do_call 结果 |
| 7 | TEE_IOC_SUPPL_RECV | 0x8010a406 | supp_recv_arg |
| 8 | TEE_IOC_SUPPL_SEND | 0x8010a407 | supp_send_arg |
| 9 | TEE_IOC_SHM_REGISTER | 0xc018a409 | shm_register_data；最终 flags 0x1a |

- 数量口径：以上 11 个结构体/9 个 ioctl 是 legacy TEE UAPI；TUI 另有 1 个私有结构 tui_shm（0x28 字节）和 8 个自定义 ioctl（0x7401–0x7408），不计入 legacy 数量。
- 鉴权/会话：CA 路径仅允许 /vendor/bin、/odm/bin、/apex/com.google.android.widevine/bin/hw（前缀后接 / 或结尾）；USER/GROUP 用 UUIDv5（SHA1、固定 namespace），APPLICATION 等返回 -EINVAL；GROUP 校验 in_egroup_p；open_session/invoke 的 do_call 失败置 ret=0xffff000e、ret_origin=2 并写回用户，仍返回 0；close_session 忽略 do_call 结果。
- 共享内存：SHM_ALLOC 普通路径使用 cmd10 得到的 2 MiB 共享池（gen_pool）；“mem” 路径 vmalloc_user 清零（原厂未清零，已修正）；SHM_REGISTER pin_user_pages_fast + 0x1a；mmap 分别按 vmalloc 逐页或首 paddr 映射；idr 管理 shm id。SHM_REGISTER 与 vmalloc “mem” 现在都经 mitee_shm_rm.c 建立 memparcel：多页 SGT → 多条目 gh_sgl_desc、host/peer ACL、hyp_assign_table、ghd_rm_mem_share()，并用 handle→SGT 链表记录；正常释放路径先发送 RPC cmd5 通知（`mitee_shm_rm_notify_free()`），再执行 ghd_rm_mem_reclaim()，错误清理路径不发 cmd5；回收失败保留 handle 并回滚权限。**运行时 Gunyah 行为未验证；cmd5 的固件处理语义未真机验证（U52）。**
- 调用引擎：原厂 worker kthread/TX-RX 16 槽/0xec 上限线协议保留；重写改为 call_lock 串行 + 同步收发，带 10 s 超时；错误返回负 errno、不再 BUG；RPC 3/5/6/7 内联；0x5a 统一返回 `0xffff000a` 且不改参数（TUI/secmem 安全降级，完整功能 BLOCKED）；cmd 4/0x14/0x15 走 supp。详见 mitee/SPEC.md §5、§6、§9。
- 设备与节点：自建 class “tee”，/dev/tee0、/dev/teepriv0；sysfs implementation_id 等属性；模块 init 依赖 DT xiaomi,mitee；TUI 默认禁用，`tui-supported` 不再产生可用的 TUI 设备节点。
- IPC：xiaomi,mitee-hlos-ipc 平台驱动；gh_msgq_register(5)（label 5，UNVERIFIED 冲突风险 U51）；recv kthread 使用 GH_MSGQ_NONBLOCK + 2 ms 轮询；VM 握手 msg_id 0/1/2、round_trip cmd 0xa/0xb/0xc；rm notifier 事件 0x56100008，vm_status=0xb 时清 vm_state=0（原厂保留旧值）；共享静态区/队列使用 ghd_rm_mem_share + qcom_scm_assign_mem；teardown 释放。详见 §6。
- TUI（§8，源文件保留但已安全降级）：完整实现曾有 /dev/mitee-tui、/dev/mitee-tui-supp 共享 fops、8 个 ioctl 0x7401–0x7408、tui_shm 0x28 字节用户结构/idr/refcount/anon inode fd/mmap；本轮 `mitee_tui_init()` 直接返回 -EOPNOTSUPP，不注册节点、不调用 SMC connect/signal，核心 RPC 0x5a 返回 0xffff000a 且不改参数。**完整 TUI（0x7402/0x7403/0x7405/0x7407、0x5a 回调与事件唤醒）未启用，标记 BLOCKED（U45/U46）。**
- memlog（§7）：/proc/mitee_log、/proc/mitee_log_key（0444）；cmd11 取共享区后半区，memremap WB，区域查询在首次 ioctl/读取时惰性重试（U53）；读取逻辑按 §7.3 布局（+0 key_head、+4 key_tail、+8 key_cap、+0xc log_head、+0x10 log_tail、+0x14 log_cap、+0x171 key 材料、+0x3cb 数据区）；安全化实现（不再 BUG、无全局 read_b_buf、按 count 截断、exit 清理）；**未注册 notifier/minidump、不 memset、不按行（U47）**。
- SMC 导出：mitee_smc_notify_connect/signal/data 三个 EXPORT_SYMBOL_GPL；经 round_trip 0xd；data 首块 total length、后续 3<<40、负载 args[2..4]（已按反汇编修正，U48）。
- 数量小结：当前实际注册 2 个字符设备（/dev/tee0、/dev/teepriv0；TUI 源文件保留但禁用，不注册节点）、2 个 proc 节点（/proc/mitee_log、/proc/mitee_log_key）、1 个 sysfs 属性（implementation_id）、3 个 GPL 导出符号；TUI 另保留 8 个 ioctl 的禁用实现。
- supp 修正补充：SUPPL_RECV 缓冲不足时不再重排队已取出的请求，而是以 TEE_ERROR_COMMUNICATION 失败并释放，避免被中断的 TEE 线程永久等待（mitee_supp.c）。

### 3.2 MiTEE 编译/验证状态

- 源码：mitee_core.c 1908 行、mitee_ipc.c 1131 行、mitee_tui.c 489 行、mitee_supp.c 411 行、mitee_memlog.c 320 行、mitee_shm_rm.c 280 行、mitee_smc.c 25 行、mitee.h 269 行；Kbuild 为 mitee_dlkm.o + 7 个对象。
- 验证：`scripts/check_module.sh mitee` 在第五轮 stub 配置与目标配置宏下均为 7 个 .c 全部 OK、最后一行 ALL OK (mitee)；日志 `/tmp/k90_round5/check_mitee_stub.log` 与 `check_mitee_target.log`（无 warning；旧 `logs/check_mitee.log` 为第三轮历史，未覆盖）。默认 stub 配置不能证明 Gunyah API 真实链接。
- 限制：仅 -O2 -c，无 modpost/链接/签名/加载；未运行任何真机/VM 测试（U44）。class_create 在本树为单参数，已通过实测编译。
- SIL 校验（合成数据）：tests/mitee_uapi_spec.json → check_mitee_abi.c（11 结构体/9 ioctl）由预置 clang 22.0.2 编译通过；tests/sc8581_golden_spec.json + sc8581_sim_trace.txt 经 verify_i2c_trace.py 得 VERDICT: PASS。详见 §6.3。

## 4. MiPPS（GLink / PD / auth）规格与实现摘要

### 4.1 三个模块的协议要点（详见 mipps/SPEC.md）

- mca_adsp_glink.ko（13 函数，mipps/SPEC.md §2）：
  - compatible “mca,adsp_glink”（DT 中无同名节点，由 mca 框架以 platform_device 创建）；pmic_glink 客户端注册 3 个（client #2 为 mca_adap_qbg_glink，owner 0x8009 未在 QTI 头定义）。
  - GLink 消息头 20 字节 + data；TX 总长 0x114（276 字节）= 20 B 头 + 256 B data，调用者数据最长 255 B，完整发送 276 B；早期“252 截断”已更正并记录在 SPEC §2.4。
  - 通知/回调/状态分发、read/write 长度校验、250 jiffies 超时（HZ 依赖）等。
- qcom_adsp_pd_protocol.ko（44 函数，SPEC §3）：
  - 53 槽 pd ops 表（槽位语义名多为推断）。
  - 属性读写表：0x2000c get_pd_type（0xb→0xc 条件未证实）、0x21014 get_pdos（count*12 字节，3×u32 字段顺序/单位未证实）、0x2101e get_pps_max_power 原厂用 write_prop（命名矛盾，UNVERIFIED）、VDM 命令 request_vdm_cmd/get_vdm_cmd（cmd 4/5/8 要求 16 字节，重写拒绝短缓冲/未知 cmd）、等。
  - 重写：mipps_pd_core.c 集中实现，长度/缓冲校验、拒绝越界、缓存与错误返回按 SPEC §7 修正。
- mca_pd_auth.ko（8 函数，SPEC §4）：
  - sysfs 路径 /sys/class/xm_power/typec/strategy_pd_auth/；8 个属性 show/store（PDO、认证状态、小米私有 VDM 握手等）；用户态输入 16 进制/短命令解析；私有命令 1..255 的语义与奇数长度解析顺序部分 UNVERIFIED。
  - 重写：mipps_pd_sysfs.c + mipps_pd.h，自建 class/device（若真实 mca 模块同时加载会冲突，见 MiPPS U20）。
- sc8581_sy6541.ko（108 函数，SPEC §5 与附录 A）：
  - i2c_driver 名 sc8581_charger_pump；of_match/id_table sc8581、sc8585_master、sc8585_slave；probe 参数（i2c_client, id）；remove/shutdown 返回 void；PM suspend/resume；cp-int、cp-nlpm-gpio；芯片 ID reg 0x6E（0x61/0x81/0x85/0x46，节点实际为 sc8585_master@6e）。
  - 模块参数（0444 只读，默认值）：read_only_mode=1、enable_charge_pump=0、max_ibat_ma=2000；buck_project=0（强制 I2C 地址 0x6F）。
  - 重写：mipps/src/sc8581_sy6541.c（2931 行）；保护编程、阈值编码、ADC、FSW、反向充电、IRQ/工作队列、debugfs 只读、sysfs/导出 API 等见 §5。

### 4.2 重写安全修正（详见 mipps/SPEC.md §7 与附录 A §14）

- 默认参数 0444；read_only_mode=1 时仅允许保护编程/回读与关闭输出，禁止使能/调压/充电/非保护写；使能/调压/模式切换还要求 enable_charge_pump=1。
- 全部 prop 读写校验长度；request_vdm_cmd 对 cmd 4/5/8 强制 len>=16；拒绝未知 cmd；拒绝原厂会回绕的阈值编码（如 SC8585 6500 mV USB OVP、>5400 mV OUT OVP、OCP 编码 >31、VBAT OVP >5225 mV 等）。
- set_mode 在充电使能时返回 -EBUSY；enable_charge 后回读 bit7 校验，失败自动清零并返回 -EIO；enable_ovpgate 按读回值判定并重试，读失败不再误判成功。
- remove/shutdown/probe 失败完整清理（IRQ、work、debugfs、ops 注册、GPIO、PM、设备状态）；多实例静态变量改为每设备（原厂单例的 U12 在重写中规避）。
- 未复刻 mca_log/mca_event/mca_charge_mievent/mca_hwid/mca_platform_cp_class/mca_parse_dts/mca_debugfs 框架；改用 dev_* 日志、blocking notifier、mipps_cp.h 导出 API、标准 DT 属性解析、只读 debugfs（/sys/kernel/debug/sc8581_sy6541/{registers,status}）。原厂可写寄存器的 debugfs data 属性被移除。
- 重写仍保留的未实现/未确认项：MCA event/DFX/框架接口对齐、SY6541 与双泵 DT、HAL ops 语义、事件/log 列布局、debugfs 路径与权限、阈值单位等（见 §7.2/§7.3）。

### 4.3 MiPPS 编译/验证状态

- 源码：mipps_glink.c 665 行、mipps_pd_core.c 906 行、mipps_pd_sysfs.c 444 行、sc8581_sy6541.c 2931 行；头文件 mipps_pd.h、mipps_internal.h、mipps_cp.h；Kbuild/Makefile。
- 验证：`scripts/check_module.sh mipps` 在第五轮 stub 配置与目标配置宏下均为全部 .c OK、最后一行 ALL OK (mipps)；日志 `/tmp/k90_round5/check_mipps_stub.log` 与 `check_mipps_target.log`。默认 stub 配置不能证明 PMIC-GLINK API 真实链接；旧 `logs/check_mipps.log` 未覆盖。
- 限制同 mitee：仅 -O2 -c；未 modpost/链接/加载。

## 5. sc8581_sy6541 寄存器与硬件保护项清单

### 5.1 寄存器总表（驱动实际使用；未列位保持原值，RMW）

| 地址 | 名称/用途 | 驱动实际读/写（位域、掩码、初值） |
|---|---|---|
| 0x00 | dump-only 未知 | 仅 dump_important_regs 读 |
| 0x01 | VBAT OVP | [4:0]=code；写前 reg&=0x7F；bit5=VBAT OVP 状态（事件 0x18） |
| 0x02 | IBAT OCP 相关 | SC v1/v2：reg = reg OR 0x80 后 (reg&0xF0) OR 4；SY：(reg&~0x0C) OR 4，先清 bits1:0；bit4=IBAT OCP 状态（仅 SC v1/v2，事件 0x1D） |
| 0x03 | VUSB OVP | [3:0]=code；SC init reg&=0x7F；SY init reg = reg OR 0x80；bit5=状态（事件 0x17） |
| 0x04 | VWPC OVP | [3:0]=code；bit5=状态（事件 0x1A） |
| 0x05 | BUS OVP / OUT OVP | BUS OVP：v1/v2 [7:2] mask 0xFC，v3 [5:2] mask 0x3C；OUT OVP：[1:0] mask 0x03；读回均校验 |
| 0x06 | BUS OCP | [4:0]=code；写前清 bit7；bit5=状态（事件 0x1E） |
| 0x07 | BUS UCP 控制 | init：(reg&~0x30) OR 0x10；busucp(1) 依次清 bit7/bit1/bit3，busucp(0) 置位；bit0=状态（事件 0x1F） |
| 0x08 | PMID2OUT OVP | [2:0]=code；写前清 bit7；bit3=状态（事件 0x1B） |
| 0x09 | PMID2OUT UVP | [2:0]=code；bit3=状态（事件 0x1C）；仅 SC |
| 0x0A | 状态/故障 | bit7 POR_FLAG(0x22)；bit4 VBUS_ERRORHI_STAT；bit3 VBUS_ERRORLO_STAT；bit1=1 正常（SY get_charge_enable）；bit0 CBOOT 状态（0x20 边沿事件） |
| 0x0B | 控制 1 | bit7=charge_en；bit6=QB；bit5=acdrv_manual；bit4=wpcgate；bit3=ovpgate；原厂 init 置 [5:3]=0x38（重写只做保护，不置位） |
| 0x0C | FSW | SC v1/v2：[300,1075] step 25，[7:3] mask 0xF8；SC v3：[180,1080] step 60，[6:3] mask 0x78；SY：[300,1050] step 50，[6:3]；init 写 600；SC v3 init 0x42=0x82 |
| 0x0D | 超时/看门狗 | init：(reg&0xC0) OR (reg&7) OR 0x28；ops SC 写全字节 param，SY (reg&0xC0) OR (param&0x3F) |
| 0x0E | 模式/全局 | init 置 bit3；SC 清 bit7；v!=3 清 bit4；[2:0]=work_mode |
| 0x0F | OVPGATE 状态 | bit7=ovpgate 状态；SC vendor2 init 置 bit5 |
| 0x10 | 状态 1 | bit0=USB 在线（0→1 事件 0x15，1→0 事件 0x16）；bit3==0 判 VOUT UVLO(0x21)；[5:0] 全 1 判 VIN 异常；get_int_stat(index 0..5) 取 bit5..bit0，>=6 返回 0 |
| 0x11-0x12 | dump-only | 仅 dump 读 |
| 0x13 | 状态 2 | bit6=TSHUT（事件 0x24，携带 ADC ch8 u32）；bit1=VBUS OVP（事件 0x19） |
| 0x14 | dump-only | 仅 dump 读 |
| 0x15 | ADC 使能 | bit7=ADC enable（init/remove/suspend 清 0）；原厂 init 另清 bit6、bit0；重写按控制需求设置 |
| 0x16 | 中断/故障 mask | 原厂 init 清：v1/v2 全 8 位；v3 清 7/6/5/4/3/0；SY 清 7/6/5/4/3/0；保护重写按芯片保留位并回读（见 5.2） |
| 0x17-0x28 | ADC word | 0x17+2*ch，ch0..ch8；SC ch8（0x27/0x28）也用作 get_tdie；SY 0x23/0x24 也用作 get_tdie |
| 0x25 | SY RCP 控制 | bit7=RCP（SY set_rcp）；与 ADC ch7 word 重叠地址 |
| 0x40 | SC RCP 控制 | bit7=RCP（SC set_rcp） |
| 0x42 | SC8585 配置 | vendor==3 init 写 0x82 |
| 0x6C | SC VBAT alarm | [4:0]=alarm code；写前清 bit7；原厂 init/保护写回原值并校验 |
| 0x6D | SC 未知/alarm mask 类 | 原厂 init 读后原值写回；set_mode 前清 bit7；保护编程清 bit7 |
| 0x6E | 设备 ID | probe：0x61/0x81/0x85 为 SC8581/SC8585 系列，0x46 为 SY6541；HWID 命中时地址可从 0x6E 改 0x6F |
| 0x6F-0x71 | dump/配置 | SC v!=3 init reg0x70 &= ~0x08；dump 读 0x6E-0x71 4B |
| 0x74-0x76 | key 模式 | 0x76 bit0；set_key 最多 10 轮写序列 0x44,0x41,0x47,0x41,0x4D,0x41 |
| 0x7C | SC 配置 | vendor!=3 init reg = reg OR 8；vendor==2 init reg = reg OR 1 |
| 0x84 | SC key-protected | key 模式下写 3；仅 SC8585 且 support_reverse_quick_charge（U01 未验证） |
| 0xF3 | SY 配置 | SY：work_mode∈{1,2} 置 bit3，==0 清 bit3；保护编程写 bit3 并回读 |
| 0xF6 | SY 状态/配置 | SY init reg = reg OR 0x20；enable_charge 前读 0xF6 必须==0x20 |

### 5.2 保护编程与回读清单（probe 强制，即使 read_only_mode=1；失败则 probe 失败）

| 保护项 | 寄存器/掩码 | 目标值/公式 | 回读掩码与期望 |
|---|---|---|---|
| VBAT_OVP | 0x01, 0x9F | code=((max(th,4450)-4450)/25)&0x1F | 0x9F 等于 code |
| VBAT_ALARM（仅 SC） | 0x6C, 0x9F | 同 VBAT code（bat_ovp_alarm_th） | 0x9F 等于 code |
| ALARM_MASK（仅 SC） | 0x6D, 0x80 | 写 0x00（清 bit7） | 0x80 等于 0 |
| IBAT_OCP_CFG | SY：0x02, 0x0F；SC（非 SC8585）：0x02, 0x8F | SY 写 0x04；SC v1/v2 写 0x84（bit7+bit2） | SY 0x0F=0x04；SC 0x8F=0x84；SC8585 不写 |
| BUS_OCP | 0x06, 0x9F | v1/v2：code=(max(th,2500)-2500)/125；v3/SY：code=(max(th,2100)-2100)/150；&0x1F | 0x9F=code |
| BUS_UCP | 0x07, 0x8A | 清 bit7/bit1/bit3（保持其余位） | 0x8A=0x00 |
| BUS_OVP | 0x05, bus_mask（v1/v2 0xFC；SC8585 v3 0x3C） | 表 clamp 到 [min,max] 后 code；重写拒绝越界输入 | 同掩码等于 (code<<2)&bus_mask |
| OUT_OVP | 0x05, 0x03 | code=((max(th,4800)-4800)/200)&3 | 0x03=code |
| VUSB_OVP | 0x03, 0x0F | SC：v3 且 th=7500 或 v1/v2 且 th=6500→0xF；否则 (th-11000)/1000；SY：7500→0xF，否则 (th-11000)/1000 | 0x0F=code |
| VWPC_OVP | 0x04, 0x0F | 同 USB code 规则（WPC 阈值） | 0x0F=code |
| PMID2_UVP（仅 SC） | 0x09, 0x87 | v3：th<8→0，否则 5；v1/v2：th=max(th,100)，((th-100)/50)&7 | 0x87=code |
| PMID2_OVP（仅 SC） | 0x08, 0x87 | th=max(th,200)，((th-200)/100)&7 | 0x87=code |
| MODE | 0x0E, 0x07 | work_mode 表值（mode 0..7） | 0x07=work_mode |
| SY_CFG_F3（仅 SY） | 0xF3, 0x08 | work_mode==0 写 0；work_mode 1/2 写 8 | 0x08 等于对应值 |
| IRQ_MASK | 0x16 | SC8561/SC8581 清全部 8 位；SC8585/SY 保留 bits 1/2（原值&0x06），清其余 | SC8581 0xFF=0；SC8585/SY 0xF9=0 |
| 0x84（仅 SC8585 且 support_reverse） | 0x84 | key 模式下写 0x03 | 未单独回读；U01 未验证 |
| FSW | 0x0C | 默认 600；按芯片 clamp/step 分类编码 | FSW 的回读在 get_fsw 路径；init 写 600 |
| ADC/中断屏蔽 | 0x15, 0x16 | init 的控制位按 §5.1；保护函数最后校验 0x16 | 见上 |

- 回读校验：每条 prot_write 后 sc8581_prot_check 读回并按掩码比较；任何一项不一致 → prot_ok=false、返回 -EIO、probe 失败。IRQ_MASK、MODE、FSW 等也纳入校验。
- 读回/边界安全：重写拒绝越界阈值编码（不按位回绕）：BAT OVP >5225 mV、USB OVP 在 SC8585 下 6500 mV、OUT OVP >5400 mV、BUS OCP 编码 >31 等；阈值 clamp 规则与 SY 特殊值见 SPEC 4.1–4.8。
- 使能/控制保护：
  - read_only_mode=1：probe 仅读 ID/状态，普通运行时写 API 一律 -EPERM；除保护编程/回读和关闭输出外禁止所有非保护寄存器写，0x0B bits 7:3（charge_en/QB/ACDRV/WPC/OVPGATE）保持 0；唯一例外是显式 `mipps_cp_force_safe_off()` 紧急接口（会写芯片并在需要时按需申请/拉低 NLPM）。
  - enable_charge_pump=0：即使 read_only_mode=0，也拒绝 enable_charge/set_mode/调压等使能路径；关闭输出仍允许。
  - enable_charge：RMW 0x0B bit7，写后回读校验，失败则自动清零并返回 -EIO；SY 先校验 0xF6==0x20，否则重新 init 而不使能。
  - enable_ovpgate：写 0x0B bit3 后最多 10 次读回，读失败/不匹配重试并记录；重写按读回值判定，不再把读失败当成功。
  - set_mode：充电使能时返回 -EBUSY；非法 mode 显式拒绝；SY 用 0xF3 bit3 与 0x25 bit7；SC 用 0x0E 等。
  - 反向充电 set_revchg：SC 0x0E mode5 + 0x0B bit3；SY 0x0B bits6/5 + mode5；验证读回（0x0E&7、0x0B bit7/bit3 或 0x0A bit1），最多 10 次重试。
  - BUS UCP：busucp(1) 依次清 bit7/bit1/bit3；busucp(0) 依次置位；保护函数设置并回读。
  - 中断：IRQ 触发的状态读取、事件上报（0x15..0x25、MI 0x3b）、去重/清除与限速；dump 读失败时不进入异常判断（重写修复原厂误报）。
  - GPIO：cp-nlpm-gpio（仅 master 申请并拉高，msleep 400 ms）、cp-int、IRQ；重写按 DT 标准 API，不依赖原厂架构偏移。
  - PM：suspend 关 ADC、清 i2c_is_working；resume 原厂为空；i2c_complete 置 i2c_is_working=1；重写保留并明确状态，需真机验证。
- 默认参数：read_only_mode=1、enable_charge_pump=0、max_ibat_ma=2000、buck_project=0；均 0444 只读，只能重载模块修改。


## 6. 6.18 编译验证结果

> **口径提示（第五轮）**：以下 §6.1–§6.3 是第三轮历史验证摘要，本轮（第五轮）未覆盖其引用的 `logs/` 文件。第五轮最新编译/单测/ASAN/ABI/trace/符号/补丁结果与临时日志路径（`/tmp/k90_round5/`）见 `FIX_MITEE_MIPPS_P0_REPORT.md` §6.1–§6.9；默认编译是 stub 配置，目标配置宏编译只证明源码编译，真实目标链接未验证。

### 6.1 命令与环境

| 项目 | 值 |
|---|---|
| 内核基线 | /home/kokomi/kernel_work/android17-6.18/common（Makefile：6.18.39） |
| 生成头 | /home/kokomi/kernel_work/android17-6.18/out/bazel/output_user_root/65ed7b30f825c08f8ba3e68ab66147b3/execroot/_main/bazel-out/k8-fastbuild/bin/common/kernel_aarch64_headers_unpacked |
| 编译器 | /home/kokomi/kernel_work/android17-6.18/prebuilts/clang/host/linux-x86/clang-r596125/bin/clang（22.0.2） |
| 脚本 | scripts/check_module.sh（逐文件 clang -c，不调用 make/kbuild/Bazel） |
| 编译选项 | --target=aarch64-linux-gnu -std=gnu11 -nostdinc ... -D__KERNEL__ -DMODULE -DKBUILD_MODNAME=... -O2 -fno-PIC -fno-stack-protector -Wno-unused-value -c |
| 目标架构 | aarch64；-march=armv8-a -mgeneral-regs-only -mno-outline-atomics |

### 6.2 结果

| 模块 | .c 文件 | 命令 | 结果 | 日志 |
|---|---|---|---|---|
| mipps | mipps_glink.c、mipps_pd_core.c、mipps_pd_sysfs.c、sc8581_sy6541.c | bash scripts/check_module.sh mipps | 全部 OK；最后一行 ALL OK (mipps) | logs/check_mipps.log |
| mitee | mitee_core.c、mitee_supp.c、mitee_ipc.c、mitee_tui.c、mitee_memlog.c、mitee_shm_rm.c、mitee_smc.c | bash scripts/check_module.sh mitee | 全部 OK；最后一行 ALL OK (mitee) | logs/check_mitee.log |

- 编译日志：mipps 的 34 条 warning 全部来自 6.18 内核头文件（cgroup-defs.h、objpool.h、gpio/driver.h），mipps/src 自有源码 0 warning；mitee/src 自有源码 0 warning。
- -O0 说明：早期 mips 脚本在 -O0 下，mitee_supp.c 的 wait_event_interruptible 触发内核 jump_label/alternative 内联汇编 'i' 约束失败；altered 为 -O2 后两模块均编译通过。此变更只影响编译验证，不代表驱动逻辑。
- **验证边界（重要）**：以上是逐文件 clang -c 编译检查，**没有**：
  - 运行 Kbuild/kbuild/make，未做 modpost；
  - 链接生成 mitee_dlkm.ko、mipps_pd.ko、sc8581_sy6541.ko（Kbuild 的 obj-m），未生成或检查 Module.symvers、CRC、vermagic、__versions；
  - 模块签名、strip、加载/卸载、rmmod 测试；
  - 在 6.18 内核或 Redmi K90 设备上运行；
  - 触发任何内核 Bazel 目标（按任务约束禁止）。
- BTF/模块元数据：Kbuild 中已写对象列表；未生成 .mod.c/.ko，因此 depends、alias、MODULE_DEVICE_TABLE 的最终 modinfo 仍未验证。原厂依赖（mca_log 等 7 个）在重写中已去除，但真实加载顺序仍需与 ROM 的 modules.load 对齐。

### 6.3 SIL 交叉校验结果（本轮新增）

以下校验使用只读的 test_env/re_sil 工具与 re_drivers/tests/ 下的输入，不参与 Kbuild；**数据全部为合成/规格推导值，不能替代真机或原厂 HAL 实测**。

1. **MiTEE legacy TEE UAPI ABI（11 个结构体、9 个 ioctl）**
   - 输入：tests/mitee_uapi.h（clean-room legacy TEE UAPI 头，字段/常量依据 mitee/SPEC.md §4.3/§4.4 与 HAL_CROSSCHECK.md）与 tests/mitee_uapi_spec.json。
   - 命令（在 /home/kokomi/projects/k90kernel 下执行）：
     - `python3 test_env/re_sil/mitee_mock/verify_mitee_uapi.py --spec re_drivers/tests/mitee_uapi_spec.json --out re_drivers/tests/check_mitee_abi.c`
     - `/home/kokomi/kernel_work/android17-6.18/prebuilts/clang/host/linux-x86/clang-r596125/bin/clang -std=c11 -Wall -Wextra -Werror -I re_drivers/tests -c re_drivers/tests/check_mitee_abi.c -o re_drivers/logs/check_mitee_abi.o`
   - 结果：生成 103 行静态断言检查文件（11 个结构体的 sizeof 与全部字段 offsetof/字段大小、9 个 ioctl 编号）；clang 22.0.2 编译返回 0，日志 logs/check_mitee_abi.log 末行 `PASS (mitee_uapi_abi)`。
   - 边界：仅证明本地 clean-room 头与规格 JSON 一致；未对原厂 vendor HAL 二进制重新做运行时 ABI 调用，也未把 tests/ 文件纳入内核构建。
2. **SC8581 安全初始化黄金 trace（合成）**
   - 输入：tests/sc8581_golden_spec.json（chip SC8581/device_id 0x81、I2C 0x6e、CHG_EN=0x0b bit7、9 个保护寄存器前置约束、15 项期望写序列）与 tests/sc8581_sim_trace.txt（50 条 W/R 事件，模拟 probe 的 detect → disable outputs → 保护编程 → 回读）。
   - 命令：`python3 test_env/re_sil/i2c_mock/verify_i2c_trace.py --spec re_drivers/tests/sc8581_golden_spec.json --trace re_drivers/tests/sc8581_sim_trace.txt`
   - 结果：`Parsed 50 I2C events against SC8581 (device_id=0x81, vendor=SC8581)`、`VERDICT: PASS`；日志 logs/check_sc8581_i2c_sil.log。
   - 安全含义：安全模式（read_only_mode=1、enable_charge_pump=0）trace 中 CHG_EN（0x0b bit7）只在开头被清零、从未置位，未触发 `forbid_chg_en_in_safe_mode` 违例；写序列（含 0x05 的 BUS_OVP/OUT_OVP 两次 RMW、0x07 BUS_UCP 三次 RMW、0x09 PMID2_UVP 清零）与 15 项期望逐项匹配。spec 还声明了“CHG_EN 置位前必须已写 9 个保护寄存器”的约束；该校验分支只在出现 CHG_EN 置位写时检查，本安全 trace 不触发它。
   - 边界：trace 是依据驱动源码与 DT 阈值手工/脚本合成的模型，不是 I2C 逻辑分析仪或硬件捕获；它验证规格与校验器自洽、并可作为后续真实 trace 的对照基线，不代表真机 I2C 时序/芯片行为已验证。

## 7. 全部 UNVERIFIED 索引

> 说明：以下按文档汇总所有未验证编号与主题；每条的依据、影响、复核建议见对应 SPEC/文档。正文中带 UNVERIFIED 标记的句子数（grep 统计）与“汇总条目数”不同，本文两套都给出。实际实现新增加的未决项用 U44–U55 表示（已并入 mitee/SPEC.md §10）。

### 7.1 MiTEE（mitee/SPEC.md §10）

- 正文引用编号（39 个）：

| 编号 | 主题 |
|---|---|
| U01 | sec_caps=4 的含义 | 
| U01b | mitee_msgq_com_ops 第 0 qword=1 的含义 |
| U01c | optee+0x2c8 自指空链表用途 |
| U02 | /dev/tee0、/dev/teepriv0 的 devnode 权限/owner |
| U02b | implementation_id sysfs 属性默认 0444 |
| U02c | cmd10 失败后原厂仍 tee_device_alloc（pool=NULL） |
| U02d | open/invoke 的失败归零返回语义 |
| U04 | SHM_ALLOC “mem” 的 0x142/0x14a 与逐页 remap 私义 |
| U05 | tee_shm_register 的 pin_user_pages_fast 参数细节 |
| U06 | optee_check_mem_type 的 VMA 位域/pfn 判断 |
| U06d | SHM_REGISTER mmap 的 pgoff/连续 paddr 处理 |
| U06e | 登录类别仅 PUBLIC/REE_KERNEL/USER/GROUP；APPLICATION 等 -EINVAL |
| U06f | put_user/tagged-address 内联展开 |
| U06h | params_to_user 各类型写回分支 |
| U06i | to_msg_param 的 memref.c 语义（sec_world_id/地址/handle） |
| U06l | release_registered_pages 的释放分支 |
| U08 | SUPP 输出参数写回语义 |
| U09 | worker 轮询/重试计数与 0xec 参数上限边界 |
| U09b | task_alloc 失败路径 call_sem 双重 up |
| U09c | kthread_stop 可能永久阻塞/卸载挂起 |
| U10 | 3 页队列 head/tail/16 槽与 worker 轮询边界 |
| U12 | RM 事件 0x56100008、VM 名称、label 命名空间、vm stop 处理 |
| U13 | cmd10 返回 args[2]==1 的“normal cached”语义 |
| U14 | memlog 共享头 key_cap/log_cap/head/tail 定义与写入者 |
| U16 | 345 字节 key 材料内容/敏感性；0444 泄露面 |
| U18 | TUI g_user_rsp 布局/字体 shm id/total size 语义 |
| U19 | HZ/jiffies 超时换算（0x4e2 jiffies）与 TUI 响应超时 |
| U20 | TUI 0x7407 NULL 解引用、TUI 节点权限 |
| U22 | SMC data 分块 uVar5“剩余长度”来源与返回值 |
| U23 | RPC 0x5a 未找到回调时 arg->ret 不写；arg==NULL 路径 |
| U25 | shm_unregister 的 rhashtable 删除/错误清理细节 |
| U26 | secmem alloc/free sgt 布局、size 单位、链表头误用 |
| U27 | sgt_to_gh_sgl_desc 项数/字段越界断言 |
| U29 | bench 每 CPU 0x310 块、slot 31 越界 8 字节 |
| U30 | supp 请求 id 位置与 tee_shm_get_from_id NULL 未检查 |
| U31 | minidump struct md_region 在 6.18 的原型/布局 |
| U32 | queue+0x08=0x100000003000 的含义 |
| U41 | supp_wq 仅 destroy、从未创建（不可达分支） |
| U43 | tee_device_alloc 第二参数（恒 0）语义 |

- 本版新增（U44–U55，来自 §9）：

| 编号 | 主题 |
|---|---|
| U44 | 仅逐文件 clang -c；未 modpost/链接/签名/加载，Kbuild 未实际构建 |
| U45 | TUI 整体安全降级：`mitee_tui_init` 返回 -EOPNOTSUPP、不创建节点；0x5a 返回 0xffff000a；user_cmd/rsp/event_active 无固件源，完整 TUI 标记 BLOCKED |
| U46 | 完整 TUI 未启用；原 0x7403 cmdid/状态表 {3,1,1}/超时/残留响应问题与 0x7402/0x7403/poll 端到端仍无验证 |
| U47 | memlog 无 notifier 链（改 do_call note_activity）、无 minidump、不 memset、不按行/NUL、无 read_b_buf 切换、key_read 按 count、无区域也建 proc |
| U48 | SMC data 修正后的外部消费；uVar5 剩余长度未逐行确认 |
| U49 | RPC cmd 4/0x14/0x15 未实现，走 supp 可能阻塞 |
| U50 | supp 仅单 pending；无 supp_nowait/多请求；信号中断后不可中断等待 |
| U51 | 自建 class tee 冲突；peer-name 枚举；gh_msgq label 5 在 QTVM_WITH_AVF 下可能非法；与 test-msgq-oemvm 冲突 |
| U52 | SHM_REGISTER 与 vmalloc “mem” 已补多页 SGL/ghd_rm_mem_share/handle 表/unregister reclaim，正常释放前已发送 RPC cmd5；运行时 Gunyah 行为与固件 cmd5 语义未验证 |
| U53 | pool/cmd10 与 memlog/cmd11 已改为首次 ioctl/读取惰性初始化（互斥+1 s 节流重试）；TUI 整体禁用，token 路径不再尝试 |
| U54 | /dev/tee0、/dev/teepriv0 权限/owner 依赖 udev/devtmpfs；TUI 节点当前不创建 |
| U55 | 未做模块签名/SELinux/rc 适配/真机启动时序验证 |

- 未使用的编号（正文未定义，不单独列出）：U03、U07、U11、U15、U17、U21、U24、U28（已并入相邻条目或为原计划编号）。

### 7.2 MiPPS 正文 §6：27 条

1. owner 0x8009（client #2）的语义。
2. 平台 compatible mca,adsp_glink 的拼写/匹配名。
3. 250 jiffies 超时的实际墙钟时间（HZ 依赖）。
4. get_pps_max_power 用 write_prop(0x2101e) 的方向矛盾。
5. prop 0x2000c pd_type 的编码（0xb→0xc 条件）。
6. 0x21014 PDO 单位与 3×u32 字段顺序。
7. is_pd_adapter 检查 pdo_buf[0x10] 的业务含义。
8. request_vdm_cmd 的 len<4/16 越界与未知 cmd 发送 0x21003 缺陷。
9. request_vdm_cmd 返回给 store 的值（count）未逐字节验证。
10. 奇数长度 hex 字符串解析顺序（头/尾单字符）。
11. show 失败分支的字符串细节。
12. mca_event_block_notify 的 event 语义（0/5、7/0xc）。
13. mca_sysfs_create_link_group 的 sysfs 层级与归属。
14. g_adsp_pd_ops 槽位名称（仅布局/函数推断）。
15. protocol_class_pd_register_ops 参数与 port 分配语义。
16. get/set_verify_process 的 0x21002 宽度/编码。
17. support_keep_pdo 的用途。
18. protocol_class_pd_get_port_num() 返回值（假设 0）。
19. mca_pd_auth 属性表 +8 字段（0x120/0x1b4）。
20. xm_power class 与 typec 设备的归属（重写自建同名会冲突）。
21. get_power_role 替代实现（prop 0x2100e 推导）语义。
22. PD 缓存更新与错误返回偏差（set_verify_process/set_pd_verifed/set_fixed_pd_volt）。
23. MCA event/DFX 未复刻（用 glink down 模拟清理、日志代替事件上报）。
24. QTI pmic_glink 依赖（6.18 主线无，需 soc-repo qcom,qti-pmic-glink）。
25. 参数为 0444 只读（模块参数改值需重载）。
26. 构建验证范围（仅 clang -c；见 §6）。
27. qcom-battery 兼容节点未实现（request_vdm_cmd/verify_process/pd_verifed 属于外部修改版 battery）。

### 7.3 sc8581_sy6541：SC-U01–SC-U29 与 SC-H1–SC-H10

- UNVERIFIED（29 项；详见 mipps/SPEC.md 附录 A §11）：

| 编号 | 主题 | 编号 | 主题 |
|---|---|---|---|
| SC-U01 | 寄存器官方位名/未用位/0x42/0x70/0x7C/0x84/0x40/0x25/0xF3/0xF6/0x0F bit5 等 | SC-U02 | MCA 事件值/日志参数语义、CP 事件 0x15..0x25 名称 |
| SC-U03 | mode 枚举数值与 50 槽字段名顺序 | SC-U04 | +0xfc chg_mode 与 +0x100 work_mode 命名歧义 |
| SC-U05 | get_int_stat index 0..5 的业务含义/返回值 | SC-U06 | errorhl_stat 1/2 对应；battery_present 极性 |
| SC-U07 | 0x10 位定义（USB/VOUT UVLO/VIN）与 0x07 控制位 | SC-U08 | 0x0A bit1、CBOOT 与各故障状态位定义/极性 |
| SC-U09 | GPIO/IRQ 名称来源（init_name/kobject.name） | SC-U10 | queue_delayed_work_on(0x20)、wakeup 500 单位、udelay 时长 |
| SC-U11 | ic_role 非 0/1 的框架行为 | SC-U12 | 多实例/静态单例（last_usb_present 等）串扰 |
| SC-U13 | remove/shutdown 不注销 debugfs/ops/log、不 free IRQ/work | SC-U14 | suspend/resume/i2c_complete 与 ADC 恢复时序 |
| SC-U15 | DT 解析偏移、数组默认值、support_reverse 仅存在性 | SC-U16 | SY 差异（FSW 4 位、USB/WPC 特殊值、bus OVP/OCP） |
| SC-U17 | FSW 单位与阈值写后无回读 | SC-U18 | ADC 通道名/各公式单位 |
| SC-U19 | SC/SY get_tdie 与 ADC ch8 口径不一致 | SC-U20 | enable_ovpgate 读失败误判/重试返回值 |
| SC-U21 | set_rcp 位操作/日志细节 | SC-U22 | HWID（0x10004）业务含义与改地址 0x6F |
| SC-U23 | SY log context 仅 5 列（缺 IBAT）与 head 6 列 | SC-U24 | debugfs 挂载路径/属性使用/remove 清理 |
| SC-U25 | 事件去重/清除、CBOOT 第三参数、TSHUT 4B | SC-U26 | dump 读失败按 0 继续导致误报 |
| SC-U27 | OTP/看门狗：无阈值配置/超时处理 | SC-U28 | SY6541/双泵 DT、ic_role/slave 节点 |
| SC-U29 | mode 3/7 RESERVED、chg_mode BUG_ON 外部污染 |  |  |

- HAL/用户态待核对（SC-H1–SC-H10；附录 A §13.2）：

| 编号 | 待核对契约 |
|---|---|
| SC-H1 | HAL 实际使用的 ops 槽与 mode/type/index/返回值语义、TDIE 单位 |
| SC-H2 | 事件 0x15..0x25 与 MI 0x3b 的消费方/数据格式 |
| SC-H3 | 充电日志 log id 5 的列定义与 SY 缺 IBAT 是否影响解析 |
| SC-H4 | debugfs 完整路径/组名 sc85xx_00/01、sy6541_00/01 与属性是否被工厂工具使用 |
| SC-H5 | 是否双实例（master/slave）、slave DT 节点与模块加载顺序 |
| SC-H6 | 各阈值/FSW 单位、项目使用的属性、是否有非 DT 参数文件 |
| SC-H7 | SY6541 项目 DT 节点（sc8585_master 识别为 0x46）与 SY 差异接受度 |
| SC-H8 | PM/wakeup：suspend 关 ADC、resume 空、complete 置 i2c_is_working、500 ms 超时 |
| SC-H9 | DFX 是否依赖日志固定字符串/函数名/行号 |
| SC-H10 | debugfs 权限（0664/0600）与 SELinux 策略、data 写权限 |

### 7.4 DT 与 HAL 交叉核对（全部条目）

- dt/mitee_nodes.md §8 汇总（7 条；正文 UNVERIFIED 标记 16 处）：见下。
  1. /soc/mitee 与 /soc/mitee-oemvm 运行时绑定未确认；
  2. peer-name=4 解析出的 VMID 未运行态确认；
  3. qcom,test-msgq-oemvm（label 5）与 mitee 硬编码 gh_msgq_register(5) 是否冲突；
  4. qcom,gh-msgq-test / qcom,gh-dbl / qcom,gh-large-dmabuf-test 无匹配驱动；
  5. RM memory label 与 doorbell/msgq label 是否共享编号空间；
  6. /soc/tlmm-vm-mem-access qcom,label=8 与 doorbell label 语义；
  7. /hypervisor/qcom,gunyah-vm qcom,vmid=3 对应哪个具名 VM。
- dt/cp_nodes.md §5 汇总（13 条；正文标记 27 处）：
  1. i2c 总线号 i2c-N 需运行态确认；
  2. sc8585_master@6e 与 sc8581_sy6541.ko 的运行态绑定；
  3. 实际 device id/芯片类型（0x61/0x81/0x85/0x46）；
  4. 阈值属性的物理单位；
  5. bus-ovp-threshold 三个元素到 mode 的映射与完整 base/step；
  6. bus-ocp-threshold 三个元素与运行时索引；
  7. cid_gpio_int=0x708 指向 thermal trip1 的原因；
  8. mca_buckchg_jeita 的 jeita_para/volt_para 字段与单位；
  9. mca_strategy_quick_charge 的 temp/volt/vstep/curr 表字段与单位；
  10. bq27z561 属性语义/单位；
  11. mca_pd_auth 与 qcom_adsp_pd_protocol 的 VDM/PD 运行时调用链；
  12. mca_bmd btb_gpio flags/btb_bmd_scheme 语义；
  13. 各 mca_* 节点与 48 个 mca_*.ko 的绑定。
- dt/pmic_glink_nodes.md §5 汇总（6 条；正文标记 13 处）：
  1. hypervisor vmid=3 对应 VM；
  2. peer-name=2/4 的 VMID；
  3. 不同资源类型 label 是否共享命名空间；
  4. 测试节点消费者/label 语义；
  5. PD/VDM 认证是否完全经 mca,adsp_glink；
  6. qcom,battery_charger status=disabled 的实际影响。
- HAL_CROSSCHECK.md §8 汇总（9 条；正文标记 20 处）：
  1. 额外目录（odm/lib、vendor/lib、vendor/apex、system_partial、system_ext_partial、product_partial）全量字符串扫描失败（grep 退出码 2）；
  2. TEE_IOC_SHM_REGISTER_FD（0xc018a408）是否以其它路径兼容/是否被调用；
  3. mitrustedui-service 缺失，TUI 用户态与实际 0x740x 使用未知；当前 TUI 已禁用，节点不创建；
  4. /dev/mitee-tui 与 /dev/mitee-tui-supp 的 mode/owner 未知（仅在恢复完整 TUI 时需重新确认）；
  5. vendor.mitee_vm.boot_completed、ro.vendor.miface.started、vendor.mseccam.auto.start 等属性设置者，以及 vendor.teefs_state、ro.boot.tee_type、ro.vendor.mitee_support、vendor.mitee_vm.rpmb_state 的运行时消费者未确认；
  6. BAA_config_*.json（BAA_ENC）、thermal-charge.conf、thermal-gl-charge.conf、charger_diag.cfg 内容未解码；
  7. vendor/bin 为空，vendor.xiaomi.hardware.micharge-service 缺失，mca 充电用户态无法检查；
  8. 各用户态 HAL 与 TEE TA/UUID 的运行时对应关系未通过运行日志/抓包确认；
  9. libteecli/tee-supplicant 支持 tee0..tee9/teepriv0..，但 rc 只对 tee0/teepriv0 设 0660 system:system，其它索引权限未知。
- refs/README.md §5（开源参考未决项，8 条；正文标记 9 处）：
  1. soc-repo 来源/commit 未知（无 .git）；
  2. rubens-s-oss 树 API truncated，排查不完整；
  3. rubens-s-oss 的 sc8551 为 MediaTek 框架版，高通版未找到，适用性未确认；
  4. pd_policy_manager 的 PPS 20mV 步进细节未逐行核对；
  5. 6.18 主线 Gunyah 与 QTI Gunyah 的 ABI/行为兼容性未验证；
  6. 6.18 common 无 QTI pmic_glink，两套 API/固件协议兼容性未验证；
  7. 主线 bq27xxx 与小米 bq27z561_fg.c 功能等同性未逐项对比；
  8. mca_*/mitee 搜索范围有限（6 个完整分支树 + 本地树），范围外未确认。
- 统计说明：以上“正文标记”按 grep -c UNVERIFIED 统计，dt/mitee 16、dt/cp 27、dt/pmic 13、HAL 20、refs/README 9，共 85 处（旧摘要中的 68 处为早期统计口径）；DT/HAL 汇总条目为 7+13+6+9=35 条，另 refs 8 条。另 dt/mitee_nodes.md §9 有 10 条结论速查（非 UNVERIFIED）。

### 7.5 其他必须保留的未决/限制（跨越各文档）

- MiPPS 重写新增未决项已并入正文 §6 第 20–27 条（xm_power 冲突、get_power_role 替代、缓存/错误偏差、MCA event/DFX 未复刻、QTI pmic_glink 依赖、参数 0444、构建仅 -c、qcom-battery 兼容节点未实现）。
- mitee 实现新增 U44–U55（见 §7.1）。
- sc8581 的 13 项已确认原厂安全缺口与重写处理见 §8.2。
- HAL/用户态二进制缺失类未决不因重写而消失；需在带完整 ROM 的测试环境逐条闭环。

## 8. 重大风险、偏差与未完成项

### 8.1 按严重度

1. **SHM 共享运行时验证缺口（U52）**：SHM_REGISTER 与 vmalloc “mem” 已按 SPEC §6.9 用 6.18 ghd_rm_mem_share 补多页 gh_sgl_desc、handle→SGT 表、hyp_assign_table、unregister reclaim，并在正常释放前发送 RPC cmd5 通知；但未连接真实 Gunyah/MiTEE 固件，TUI 字体、多页/失败回滚路径与固件 cmd5 语义未验证。普通命令池/未注册 SHM 的 memref 仍按 paddr 编码，需与固件确认（U06i）。
2. **TUI 已安全降级但端到端不可用（U45/U46，BLOCKED）**：`mitee_tui_init()` 返回 -EOPNOTSUPP、不注册 /dev/mitee-tui*、不调用 SMC connect/signal；0x5a 返回 0xffff000a 且不改参数；完整 TUI 的 0x7402/0x7403/0x7405/0x7407、回调派发与事件唤醒未实现。
3. **RPC 覆盖不足（U49）**：cmd 4 notification、0x14 bench、0x15 I2C 未实现，统一落入 supp 转发；无 supplicant 时会阻塞。TUI/字体/bench/I2C 测试会失败。
4. **未链接/未加载（U44）**：所有功能均未经过 Kbuild、modpost、vermagic/CRC、签名和真机验证；编译脚本仅验证类型/语法。
5. **初始化时序（U53，部分闭环）**：pool/cmd10 与 memlog/cmd11 已改为首次 ioctl/读取时惰性初始化（互斥 + 1 s 节流），但尚未在 VM 晚就绪/并发 ioctl 的真实时序下验证；TUI 整体禁用，token 路径不再尝试。
6. **memlog 语义（U47）**：notifier 改为 do_call 轮询 note_activity；无 minidump、不 memset、不按行/NUL、无 read_b_buf 切换、key_read 按 count 截断；固件写入时序与用户态读取格式未联调；也存在（固件异常）环状态不一致风险（重写不会 BUG）。
7. **supp 语义（U50）**：单 pending、无 supp_nowait/多请求；请求已被取走时信号中断会不可中断等待；与 tee-supplicant 多线程/重连兼容性未测。
8. **平台/配置风险（U51/U54）**：class tee 与 in-tree optee 冲突；peer-name 枚举范围/VM 名称、msgq label 5 在 QTVM_WITH_AVF 下是否合法、与 qcom,test-msgq-oemvm 的冲突；设备节点权限依赖 udev/devtmpfs；原厂 tee-supplicant.rc 只设置 tee0/teepriv0。
9. **MiPPS 框架/HAL 缺口**：mca 事件/日志/DFX/框架接口未完全复刻，xm_power class/typec 自建可能导致冲突；micharge HAL 缺失、SC-H1–SC-H10 未核对；SY6541/双泵 DT、事件/log 列、debugfs 路径与权限、阈值单位未确认。
10. **sc8581 原厂 13 项安全缺口**：重写已处理大部分（见 §8.2），但 OTP/看门狗、事件完整去重/清除、部分 debugfs/工厂契约仍需 HAL 确认与台架验证。

### 8.2 sc8581_sy6541 原厂 13 项已确认安全/可靠性缺口及重写状态

| # | 原厂缺口 | 重写处理/状态 |
|---|---|---|
| 1 | debugfs data 可写任意 I2C 寄存器 | 移除可写 data 属性；只读 debugfs registers/status（原厂写路径不再存在） |
| 2 | debugfs show id=2 拼接无容量检查 | 重写使用 seq_file 有界输出（只读 registers/status），不再拼接任意长寄存器内容 |
| 3 | 模块级全局状态无锁、多实例串扰 | 改为 per-chip 状态 + mutex（mipps_cp 单实例 g_cp，但状态在 chip 结构）；多实例并发仍需验证 |
| 4 | remove 不注销 debugfs/ops/log、不 free IRQ/work，probe 失败无清理，UAF | 重写完整注销 debugfs/IRQ/work/GPIO/notifier/ops、probe 失败回滚 |
| 5 | I2C 读失败按默认值继续；dump 读失败误报故障；ADC 失败不写 out | 保护编程失败即返回；回读校验失败 probe 失败；dump/ADC 读失败返回错误不再误判 |
| 6 | 事件不清除、不去重、不限速，中断风暴放大 | 改用 blocking notifier + 状态判定；完整去重/清除/限速仍需按 SC-U25/H2 与框架对齐（未完全解决） |
| 7 | 阈值写后无回读、错误不返回 | 所有保护寄存器写后逐项回读；不一致则 fail；保护编程无条件执行 |
| 8 | 日志放大（每次 dump 全寄存器） | 重写以 dev_* 日志与只读寄存器快照为主；仍保留诊断 dump，建议加运行开关/限速 |
| 9 | slave 不申请 nlpm GPIO 但 shutdown 仍操作 | 重写仅 master 申请/驱动 nlpm GPIO；slave 路径不访问未申请的 GPIO |
| 10 | HWID 命中 EN BUCK 后改 I2C 地址 0x6F 且无回退 | 用 buck_project 参数（默认 0，不强制改地址）；命中失败不适用于默认路径；需确认项目 HWID（SC-U22） |
| 11 | SY enable_charge 在 0xF6!=0x20 时调用完整 init；SY TDIE 仅低 8 位；log 缺 IBAT | 重写 SY enable 前检查 0xF6==0x20，否则拒绝（不自动 init）；TDIE/log 口径仍按原厂（SC-U19/U23 未决） |
| 12 | 无 OTP 阈值配置与看门狗超时处理 | 重写仅保留 0x0D init 与硬件 TSHUT/超时状态；未新增 OTP/看门狗恢复（SC-U27 未决） |
| 13 | OVPGATE 静态位图/flag 多实例误开关 | 重写将 OVPGATE 状态放入 per-chip，写后读回；多片/双泵并发仍需验证 |

### 8.3 未解决但已明确记录的 MiPPS 行为差异

- 原厂 PD 缓存先更新、错误忽略；新实现只在 ADSP 写成功后更新并返回错误（第 22 条）。
- set_fixed_pd_volt 在 verify_process!=0 时新实现返回 -EBUSY（原厂静默不写返回 0）。
- get_power_role 新实现由 prop 0x2100e 推导（原厂调外部 protocol_class_pd_get_power_role，是否等价未证实）。
- MCA event/DFX 以日志/notifier 替代，事件 0/5 清缓存用 glink down 模拟。
- qcom-battery 兼容 sysfs 节点未实现（外部修改版 qti_battery_charger 才提供）。
- 新实现不加载 mca_log/mca_event/mca_charge_mievent/mca_sysfs/mca_platform_cp_class/mca_hwid/mca_parse_dts，需删除原厂对应依赖或调整加载顺序。

## 9. 复现与证据命令

> 第五轮复现命令与临时日志索引见 `FIX_MITEE_MIPPS_P0_REPORT.md` §6.8 与 §9；以下内容为第三轮及更早的历史记录，所引用的 `logs/` 文件本轮未覆盖。

- 规格与源码：
  - wc -l mitee/SPEC.md mipps/SPEC.md → 1889 / 1503 行。
  - grep -n '^## ' mitee/SPEC.md → §0–§10；mipps/SPEC.md → §0–§7 + 附录 A §0–§14。
  - wc -l mitee/src/*.c mipps/src/*.c → 见 §3.2/§4.3。
- 编译：
  - bash scripts/check_module.sh mipps → ALL OK (mipps)，logs/check_mipps.log。
  - bash scripts/check_module.sh mitee → ALL OK (mitee)，logs/check_mitee.log。
  - grep -n 'warning:' logs/check_mipps.log | grep re_drivers/ → 无自有源码 warning。
- SIL（以下命令在 /home/kokomi/projects/k90kernel 下执行；工具在 test_env/re_sil，只读使用）：
  - `python3 test_env/re_sil/mitee_mock/verify_mitee_uapi.py --spec re_drivers/tests/mitee_uapi_spec.json --out re_drivers/tests/check_mitee_abi.c` → 生成 103 行静态断言；再用预置 clang 22.0.2 `-std=c11 -Wall -Wextra -Werror -I re_drivers/tests -c re_drivers/tests/check_mitee_abi.c -o re_drivers/logs/check_mitee_abi.o` → 编译返回 0，logs/check_mitee_abi.log。
  - `python3 test_env/re_sil/i2c_mock/verify_i2c_trace.py --spec re_drivers/tests/sc8581_golden_spec.json --trace re_drivers/tests/sc8581_sim_trace.txt` → Parsed 50 I2C events、VERDICT: PASS，logs/check_sc8581_i2c_sil.log。
- 函数数：wc -l mitee/meta/mitee_dlkm.functions.sorted.txt（182）、mipps/meta/*.functions.sorted.txt（13/44/8/108）。
- UNVERIFIED 计数：grep -c UNVERIFIED dt/mitee_nodes.md dt/cp_nodes.md dt/pmic_glink_nodes.md HAL_CROSSCHECK.md → 16/27/13/20（共 76）。
- 未运行：Bazel、kbuild/make、modpost、模块链接、签名、真机加载（按约束/环境限制）。

## 10. 建议后续工作（优先级）

1. **构建与装载闭环（U44）**：在允许的 6.18 构建环境执行 Kbuild，生成 mitee_dlkm.ko/mipps 模块，检查 modpost/CRC/vermagic/depends，做加载/卸载、supsend 与内存压力测试。
2. **验证 MiTEE SHM 共享（U52）**：代码已补多页 gh_sgl_desc、ghd_rm_mem_share、handle→SGT 表、unregister reclaim 与释放前 RPC cmd5；需在真实固件/设备验证 TUI 字体、多页/非连续页、失败回滚、并发释放与固件对 cmd5 的处理，并确认普通池路径 memref 使用 paddr 是否与固件约定一致。
3. **完整 TUI 恢复需先补协议证据（U45/U46/U49，BLOCKED）**：确认 0x5a 回调结构、id0=1/id1=3 的 params[1].attr/params[2] memref 约定、0x7402/0x7403 响应表/超时/唤醒后再实现；同时处理 cmd 4 notification、0x14 bench、0x15 I2C 的明确拒绝/协议错误。
4. **memlog 与初始化时序（U47/U53）**：与固件/用户态确认读取格式（行/NUL/key count/minidump）；pool/cmd10 与 memlog/cmd11 已改为首次 ioctl/读取惰性初始化，需验证 VM 晚就绪/并发时序；TUI token 路径已随 TUI 禁用停用。
5. **supp 并发（U50/U51/U54）**：与 tee-supplicant 对齐多请求/重连/信号语义；确认 class tee/peer-name/label 5/测试节点冲突；配置节点权限；补 SELinux/init rc。
6. **MiPPS/电荷泵 HAL 闭环（SC-H1–SC-H10）**：逐条确认 ops 槽、事件、日志列、debugfs 路径、DT 单位、SY/双泵、PM/wakeup、DFX 字符串、debugfs 权限；在完整 ROM/台架环境验证保护阈值、读回与故障注入。
7. **测试**：阈值编码表驱动单测（clamp、USB/WPC 特殊值、负值回绕、边界 mode）；I2C 故障注入；SC/SY probe/init/ADC/PM/反向充电；多实例/并发/debugfs/remove；TEE UAPI 兼容测试（11 结构体/9 ioctl/未知 ioctl -EINVAL、CA 鉴权、supp 请求）；SMC 导出符号测试。
8. **清理与文档**：按最终确认结果回写各 SPEC 的 UNVERIFIED（收敛 Uxx/SC-Uxx/SC-Hxx）；确保 SUMMARY 与源码注释一致；删除或标注不再需要的草稿。
