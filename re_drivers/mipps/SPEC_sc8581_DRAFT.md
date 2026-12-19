# SC8581 / SY6541 充电泵驱动逆向规格（DRAFT v0.1）

> 状态：DRAFT，供重写 sc8581_sy6541.c 使用。依据：mipps/orig/sc8581_sy6541.ko（未 strip）、
> decompiled/sc8581_sy6541.decomp.c、disasm/rodata/data、meta/* 以及 vendor_dlkm 内 mca_*.ko 的只读分析。
> SC 指 SC8561/SC8581/SC8585 共用的代码（chip_vendor 1/2/3），SY 指 SY6541（chip_vendor 5）。
> 不确定项正文以 (Uxx) 或 /* UNVERIFIED: Uxx ... */ 形式引用，统一汇总见第 11 节
> （共 29 条，U01–U29；HAL 交叉核对项 H1–H10 另计）。

## 0. 结论摘要

1. 单个 i2c_driver（driver.name = sc8581_charger_pump）绑定 compatible sc8581 / sc8585_master /
   sc8585_slave；DT 实际节点 sc8585_master@6e。probe 内按 reg 0x6E 的芯片 ID 分流：
   SC8561(0x61,vendor=1)、SC8581(0x81,vendor=2)、SC8585(0x85,vendor=3)、SY6541(0x46,vendor=5)。
   SY6541 复用 SC 的 probe 与结构，但初始化/模式/阈值/ADC/dump/ops 表都是独立的第二套代码。
2. I2C 只用 i2c_smbus_read_byte_data / write_byte_data / read_word_data / read_i2c_block_data；
   无 regmap、无锁。ADC word 地址 = 0x17 + 2*ch。
3. 对外注册三件套：platform_class_cp_ops、MCA charge log、debugfs 组；另有
   mca_event_block_notify(3,event,data) 事件和失败路径上的 mca_charge_mievent_report(0x3b,...,2)。
4. 安全缺口：debugfs 的 data 属性可写任意 I2C 寄存器；静态状态（last_usb_present、cboot 边沿、
   ovpgate 位图、reg_info_0/1）是模块级全局，多实例互相污染；remove/shutdown 不注销资源；
   无并发锁；事件无清除/去重。
5. 阈值全部为整数公式（clamp -> base -> step -> 位域）。写后不回读校验；只有 ovpgate、
   revchg 模式/ovpgate、SY enable_charge(0xF6==0x20) 有回读/守卫。

## 1. 二进制与地址约定

- .text 文件偏移 0x3228、大小 0x8ef4；.rodata 0x588/0x2ca0；.data 0x70/0x518；.bss 0x28；
  .init.text 0x30；.exit.text 0x28。未 strip：108 个 FUNC（含 SC/SY 同名两份）与全部局部数据符号。
- 本文地址均为 ELF 符号值（.text 内偏移；init_module/cleanup_module 在 .init/.exit.text，值均为 4）。
  Ghidra 标签地址（0010xxxx）与 ELF 地址有固定偏移且易与 .text 基址混淆，本文不换算，只用
  函数名@ELF 地址。
- sc8581_device 大小 0x1b0、25 成员（BTF，成员偏移 bits/8：0,8,16,24,32,40,144,152,212,224,225,
  252,256,260,264,268,272,276,280,416,420,424,428,429,430）。
- mca_hwid 布局由 mca_hwid.ko 反汇编确认（大小 0x28）：+0 platform_version、+4 country_version、
  +8 major_version、+0xc minor_version、+0x10 build_version、+0x14 build_adc、+0x18 product_adc、
  +0x1c hwid_value、+0x20 product_name(char*)。
- 枚举（mca_event / mca_charge_mievent / cp_vendor / platform_class_cp_mode / ops 槽位）由
  .BTF 字符串顺序与代码行为推断，标 UNVERIFIED。

## 2. 设备模型、probe 与设备树

### 2.1 i2c_driver / of_match / PM

- sc8581_driver @ .data+0x60（0x110B）：probe=sc8581_probe@0x6e4、remove=sc8581_remove@0xfcc、
  shutdown=sc8581_shutdown@0x10a0；driver.name="sc8581_charger_pump"；of_match_table=driver+0x58
  -> .rodata+0x27d8；pm=driver+0xa8 -> .rodata+0x2af8。
- of_match_table 4 项（每项 200B）：sc8581、sc8585_master、sc8585_slave、空；data 全 0。
  MODULE_ALIAS 的 C* 项不在 of_match_table 中；DT 的 sc8585_master 命中第 2 项。
- PM ops：suspend=sc8581_suspend@0x6874、resume=sc8581_resume@0x6980、
  complete=sc8581_i2c_complete@0x6824、prepare=NULL（U14）。
- init_module：i2c_register_driver(&__this_module, &sc8581_driver)；cleanup_module：i2c_del_driver。
- modinfo：name=sc8581_sy6541，vermagic 6.6.57-android15-8-g285eafa240f9-4k SMP preempt mod_unload
  modversions aarch64；depends=mca_log,mca_event,mca_charge_mievent,mca_sysfs,mca_platform_cp_class,
  mca_hwid,mca_parse_dts。

### 2.2 sc8581_probe（ELF 0x6e4，size 2276）流程

1. devm_kmalloc(client->dev, 0x1b0, 0xdc0)（client->dev 在 client+0x20）；失败返回 -ENOMEM。
2. 调 mca_get_hwid_info()：返回 NULL -> log "get hwid info failed" + "normal CP addr"；
   非 NULL 且 platform_version(+0)==3 且 hwid_value(+0x1c)==0x10004 -> 写
   *(u16*)(client+2)=0x6f（i2c_client.addr），log "adjust en buck CP addr"；否则 log
   "normal CP addr"。（probe 内联函数名 mca_cp_is_en_buck_project_hwid；U22）
3. dev->client=client(+0)、dev->dev=client->dev(+8)；写 *(client+0xb8)=dev
   （client+0xb8 即 client->dev.driver_data，dev 内 +0x98）；dev->client=client 供 I2C。
4. DT 指针 = *(long*)(client+0x320)（client->dev.of_node）；NULL -> log
   "device tree info missing" 并失败。（U15：偏移需按目标内核核对；重写用标准 API）
5. 解析 DT（2.5）。ic_role 默认 0。
6. ic_role==0（master）才处理 nlpm GPIO：devm_gpio_request(dev, nlpm_gpio, name)；
   gpiod_direction_output_raw(gpio_to_desc(gpio),1)；msleep(400)。失败仅 log；
   slave 不碰 GPIO。
7. 芯片识别（2.3）。
8. SC 分支成功时：写 chip_vendor(+0x104)=1/2/3；手工初始化 delayed_work（work.data=
   0xfffffffe0，entry 自环，work.func=+0x130=sc8581_irq_handler，init_timer_key(+0x148,
   delayed_work_timer_fn, 0x200000, 0, 0)）；申请 cp-int GPIO(+0x1a0)（devm_gpio_request、
   gpiod_to_irq -> dev->irq+0x1a4）；request_threaded_irq(irq, sc8581_int_isr, NULL, 0x2002,
   name, dev)；irq_set_irq_wake(irq,1)；sc8581_init_device(dev)；成功后
   queue_delayed_work_on(0x20, system_wq, &work, 0)；*(u16*)(+0x1ac)=0x0101
   （ovpgate_en=1, i2c_is_working=1）；reg_info_0=0, reg_info_1=1；chip_ok(+0xe0)=1；
   debugfs 组名 sc85xx_01(ic_role==1)/sc85xx_00；mca_debugfs_create_group(name,
   &cp_debugfs_field_tbl, 3, dev)；platform_class_cp_register_ops(ic_role, &sc8581_chg_ops, dev)；
   mca_log_charge_log_register(5, &g_sc8581_log_ops, dev)；device_set_wakeup_capable(dev,1)、
   device_wakeup_enable(dev)；log "probe success %d"，返回 0。
9. 失败路径：log "failed to int irq"/"failed to init sc8581"/"failed to detect device" 等，
   返回 -1。检测失败、invalid ID、init 失败时 mca_charge_mievent_report(0x3b, &local_40, 2)，
   local_40 被初始化为 0（8B，仅传 2B 有效）。（U02）

### 2.3 芯片识别与 SY6541 分支

- is_sy6541_cp@0x6a34：读 0x6E，最多 5 次，失败 msleep(100)。==0x46 -> SY6541；
  5 次失败返回负错误。
- sc8581_probe 先调 is_sy6541_cp：
  - 0x46：log "start sy6541 probe"，chip_vendor=5，调用 sy6541_probe@0x6c60(dev) 后直接
    返回其结果（不再执行 SC 的 ID/IRQ/init）。
  - 负：log "failed to sy6541 cp"，mca_event_block_notify(3,0x23,0)，返回 -1。
- SC 分支读 0x6E（同样 5 次重试，log "failed to read device id, retry count = %d"、
  "failed to detect CP device. retry %d times"）：0x61->1、0x85->3、0x81->2；
  其他 -> log "device_id is invalid" 并失败（MI 0x3b）。
- sy6541_probe（0x6c60，size 556）：不解析 DT、不判 ID、不调用 sc8581_init_device。
  同样申请 cp-int GPIO 与 IRQ（handler=sy6541_int_isr）；调 sy6541_init_device(dev)（void）；
  delayed_work 初始化（func=sy6541_irq_handler）+ queue_delayed_work_on(0x20,...)；
  写 0x101；reg_info_0/1=0/1；chip_ok=1；debugfs 组名 sy6541_01/sy6541_00，表
  cp_sy6541_debugfs_field_tbl；platform_class_cp_register_ops(ic_role, &sy6541_chg_ops, dev)；
  mca_log_charge_log_register(5, &g_sy6541_log_ops, dev)；wakeup；log "probe success %d"；
  失败返回 -1。

### 2.4 sc8581_device 字段（代码 + BTF 确认）

| 偏移 | 大小 | 用途 |
|---|---|---|
| +0x00 | ptr | i2c_client*（所有 i2c_smbus 调用用 *dev） |
| +0x08 | ptr | struct device*（client->dev） |
| +0x28..0x90 | 0x68 | BTF 结构块（未使用） |
| +0x90 | ptr | 未使用（BTF） |
| +0x98 | u32 | bat_ovp_th（默认 4500） |
| +0x9c | u32 | bat_ovp_alarm_th（默认 4400） |
| +0xa0 | u32 | wpc_ovp_th（默认 22000） |
| +0xa4 | u32 | out_ovp_th（默认 5000） |
| +0xa8 | u32 | pmid2out_uvp_th（默认 100） |
| +0xac | u32 | pmid2out_ovp_th（默认 600） |
| +0xb0..0xb8 | u32[3] | bus_ovp_th（无默认，缺省 0） |
| +0xbc..0xc4 | u32[3] | usb_ovp_th（无默认） |
| +0xc8..0xd0 | u32[3] | bus_ocp_th（无默认） |
| +0xd4 | u32 | fsw max（SC v1/2=1075,v3=1080；SY=1050） |
| +0xd8 | u32 | fsw min（SC v1/2=300,v3=180；SY=300） |
| +0xdc | u32 | fsw step（SC v1/2=25,v3=60；SY=50） |
| +0xe0 | u8 | chip_ok（ops get_present；probe=1） |
| +0xe1 | char[] | log_tag（4B "[0]"/"[1]"） |
| +0xfc | u32 | chg_mode 表值（阈值索引，{0,1,2,2,0,1,2,2}） |
| +0x100 | u32 | work_mode 表值（写 0x0E，{0,1,2,2,4,5,6,6}） |
| +0x104 | u32 | chip_vendor（1/2/3/5） |
| +0x108 | u32 | BTF 成员（adc_mode? 未用） |
| +0x10c | u32 | BTF 成员（product_cfg? 未用） |
| +0x110 | ptr | 未用 |
| +0x114 | int | ic_role（DT，默认 0） |
| +0x118 | delayed_work | 0x88B；work.func=+0x130；timer=+0x148 |
| +0x1a0 | int | irq_gpio（DT cp-int） |
| +0x1a4 | int | irq |
| +0x1a8 | int | nlpm_gpio（DT cp-nlpm-gpio） |
| +0x1ac | u8 | ovpgate_en（probe=1） |
| +0x1ad | u8 | i2c_is_working（probe/complete=1，suspend=0） |
| +0x1ae | bool | support_reverse_quick_charge |

/* U01：+0x28 块、+0x90、+0x108、+0x10c、+0x110 的确切类型/名字未完全解码，代码未用，重写可删除 */

### 2.5 DT 属性（sc8585_master@6e 实例 + 缺省）

| 属性 | 类型 | 缺省 | 实例值 | 去向 | 备注 |
|---|---|---|---|---|---|
| compatible | str | - | sc8585_master | of_match | 另 sc8581/sc8585_slave |
| reg | u32 | - | 0x6e | i2c addr | HWID 命中时改 0x6f |
| ic_role | u32 | 0 | 缺省 | +0x114 | 0=master，1=slave；非 1 按 [0]/_00 处理但原值传框架（U11） |
| cp-int | gpio | 必需 | tlmm 0x44(68) | +0x1a0 | of_get_named_gpio；失败 probe 失败 |
| cp-nlpm-gpio | gpio | 必需 | tlmm 0x6e(110) | +0x1a8 | 仅 master 申请/输出高/msleep(400) |
| bat-ovp-threshold | u32 mV | 4500 | 4750 | +0x98 | ->0x01[4:0]，clamp>=4450 |
| bat-ovp-alarm-threshold | u32 mV | 4400 | 4650 | +0x9c | ->0x6C[4:0]，clamp>=4450 |
| bus-ovp-threshold | u32[3] mV | 无(0) | 21000,11000,6000 | +0xb0..b8 | 按 chg_mode 选元素 |
| usb-ovp-threshold | u32[3] mV | 无(0) | 21000,14000,6500 | +0xbc..c4 | 按 chg_mode |
| bus-ocp-threshold | u32[3] mA | 无(0) | 5100,5850,5000 | +0xc8..d0 | 按 chg_mode |
| wpc-ovp-threshold | u32 mV | 22000 | 21000 | +0xa0 | 单值 |
| out-ovp-threshold | u32 mV | 5000 | 5000 | +0xa4 | 单值 |
| pmid2-uvp-threshold | u32 mV | 100 | 100 | +0xa8 | 单值 |
| pmid2-ovp-threshold | u32 mV | 600 | 600 | +0xac | 单值 |
| support_reverse_quick_charge | 标志 | false | 存在 | +0x1ae | of_find_property 非空即 true（U15） |

API：mca_parse_dts_u32(np,name,&out,defval)（ic_role defval=0）；
mca_parse_dts_u32_array(np,name,arr,3)（无默认，缺属性保持 0）。
解析指针来自 client->dev.of_node（U15）。DT 中 master 节点无 ic_role 属性。

### 2.6 GPIO / IRQ / PM / remove / shutdown

- IRQ：cp-int -> gpiod_to_irq -> request_threaded_irq(irq, X_int_isr, NULL, 0x2002, name, dev)；
  0x2002 = IRQF_ONESHOT(0x2000)|IRQF_TRIGGER_FALLING(0x2)；irq_set_irq_wake(irq,1)。
  name 取 dev->init_name 或 kobject.name（plVar5[0xe] 非空用其，否则 *plVar5）。（U09）
- int_isr@0x2cd8（SC）/0x75f4（SY）：log "sc8581_int_isr"；pm_wakeup_dev_event(dev, 500, 1)；
  queue_delayed_work_on(0x20, system_wq, &work, 0)；return 1（IRQ_HANDLED）。（U10）
- suspend：log "sc8581 suspend!"；vendor==5 -> sy_cp_enable_adc(dev,0)，否则
  reg0x15 &= 0x7F（关 ADC）；SC 分支最后恒返回 0；dev->i2c_is_working=0。
- resume：空，返回 0。
- complete：从 dev->driver_data(+0x98) 取 dev；i2c_is_working=1；log "sc8581 i2c complete!"。
  （U14）
- remove：vendor==5 -> sy_cp_enable_adc(dev,0)，否则 reg0x15 &= 0x7F；不注销 debugfs/ops/log。（U13）
- shutdown：关 ADC；gpio_to_desc(nlpm_gpio) -> gpiod_direction_output_raw(desc,0)；
  失败 log "unable to reset adc and nlpm fail"；log "sc8581 shutdown!"。
  对 slave 也无条件执行（slave 未申请 nlpm gpio）。（U13）
- 并发：无锁。probe（进程）、int_isr（硬中断，仅 PM+queue）、work、debugfs 用户态之间
  可并发访问同一 i2c_client；重写必须加锁并避免硬中断中做 I2C。

## 3. I2C 寄存器总表

说明：R/W 为驱动实际读写；多位寄存器未列出的位保持原值（RMW）。SC/SY 相同的只列一次。

| 地址 | 名称/用途（行为推断） | 读 | 驱动写入/位域 | 依据 |
|---|---|---|---|---|
| 0x00 | dump-only 未知 | dump | — | dump_important_regs |
| 0x01 | VBAT OVP | R | [4:0]=((max(th,4450)-4450)/25)&0x1F；写前 reg&=0x7F；bit5=状态(事件0x18) | set_operation_mode、dump |
| 0x02 | IBAT OCP 相关 | R | SC 非 v3：reg|=0x80；再 (reg&0xF0)|4；SY：(reg&~3) 清 bits1:0，再 (reg&~0xC)|4；bit4=状态(仅 SC 非 v3，事件0x1D) | set_mode、dump |
| 0x03 | VUSB OVP | R | [3:0]=USB OVP code；SC init 写 reg&0x7F；SY init 写 reg|0x80；bit5=状态(0x17) | init、set_mode、dump |
| 0x04 | VWPC OVP | R | [3:0]=WPC OVP code；bit5=状态(0x1A) | set_mode、dump |
| 0x05 | BUS OVP / OUT OVP | R | [7:2](v1/2 mask 0xFC) 或 [5:2](v3 mask 0x3C)=BUS OVP；[1:0]=OUT OVP | set_mode、dump |
| 0x06 | BUS OCP | R | [4:0]=BUS OCP code；set_mode 前清 bit7；bit5=状态(0x1E) | set_mode、dump |
| 0x07 | BUS UCP 控制 | R | init：(reg&~0x30)|0x10；busucp(1) 依次清 bit7,bit1,bit3；busucp(0) 依次置位；bit0=状态(0x1F) | init、enable_busucp、dump |
| 0x08 | PMID2OUT OVP | R | [2:0]=code；set_mode 前清 bit7；bit3=状态(0x1B) | set_mode、dump |
| 0x09 | PMID2OUT UVP | R | [2:0]=code；bit3=状态(0x1C) | set_mode、set_pmid2outuvp_th、dump |
| 0x0A | 状态/故障 | R | 见 3.3 | dump、get_errorhl_stat、SY get_charge_enable |
| 0x0B | 控制 1 | R | bit7=charge_en；bit6=QB；bit5=acdrv_manual；bit4=wpcgate；bit3=ovpgate；init 置 [5:3]=0x38 | 多处 |
| 0x0C | FSW | R | 见 4.7；SC init 先 reg|=3 | set_fsw、init |
| 0x0D | 超时/看门狗 | R | init：(reg&0xC0)|(reg&7)|0x28；ops SC 写全字节 param；SY (reg&0xC0)|(param&0x3F) | init、ops |
| 0x0E | 模式/全局 | R | init 置 bit3（SC 随后清 bit7；vendor!=3 清 bit4）；[2:0]=work_mode | init、set_mode、get_mode |
| 0x0F | OVPGATE 状态 | R | bit7=ovpgate 状态；SC vendor2 init 置 bit5 | get_ovpgate_status、init |
| 0x10 | 状态 1 | R | 见 3.3 | dump、irq_handler、get_int_stat |
| 0x11-0x12 | dump-only | R | — | dump |
| 0x13 | 状态 2 | R | 见 3.3 | dump |
| 0x14 | dump-only | R | — | dump |
| 0x15 | ADC 使能/掩码 | R | bit7=ADC enable（enable_adc 置/清；init/remove/suspend 清 0）；init 另清 bit6、bit0 | init、enable_adc、remove/suspend |
| 0x16 | 中断/故障 mask | R | init 清：v1/2 全 8 位（7,6,5,4,3,2,1,0）；v3 清 7,6,5,4,3,0；SY 清 7,6,5,4,3,0 | init |
| 0x17..0x26 | ADC ch0..ch7 word（0x17+2*ch） | read_word | — | cp_get_adc_data |
| 0x23..0x24 | SY get_tdie 高/低字节（与 ch6 word 重叠） | R | — | ops get_tdie SY |
| 0x27..0x28 | SC ch8 TDIE word / SC get_tdie 高/低字节 | R | — | cp_get_adc_data、get_tdie SC |
| 0x40 | SC RCP 控制 | R | bit7=RCP 使能（set_rcp） | set_rcp SC |
| 0x42 | SC8585 配置 | — | vendor==3 init 写 0x82 | init SC |
| 0x6C | SC Vbat alarm | R | [4:0]=alarm code；写前清 bit7；init 读后原值写回 | set_mode、init |
| 0x6D | SC 未知（alarm mask 类） | R | init 读后原值写回；set_mode 前清 bit7 | init、set_mode |
| 0x6E | 设备 ID | R | — | probe、is_sy6541_cp、dump |
| 0x6F-0x71 | dump/配置（0x70 bit3 清） | R | SC 非 v3 init：reg0x70 &= ~0x08；dump 读 0x6E-0x71 4B | init、dump |
| 0x74-0x76 | key 模式 | R 0x76 bit0 | set_key 序列写 0x76：44,41,47,41,4D,41（最多 10 轮） | sc8581_set_key |
| 0x7C | SC 配置 | R | vendor!=3 init reg|=8；vendor==2 init reg|=1 | init SC |
| 0x84 | SC key-protected 设置 | — | key 模式下写 3；仅 v3 且 support_reverse_quick_charge | set_pmid2outuvp_th |
| 0xF3 | SY 配置 | R | work_mode∈{1,2} 置 bit3；==0 清 bit3 | sy6541_set_mode |
| 0xF6 | SY 状态/配置 | R | init reg|=0x20；enable_charge 要求 ==0x20 | SY init、enable_charge |

/* U01：0x00/0x11/0x12/0x14 与 0x42/0x70/0x7C/0x84/0xF3/0xF6/0x40/0x25 的官方位义未知 */

### 3.3 状态寄存器位（驱动实际使用）

- 0x0A：bit1==1 正常（dump 跳过异常判断；SY get_charge_enable 读 bit1）；bit7=POR_FLAG(0x22)；
  bit4=VBUS_ERRORHI_STAT；bit3=VBUS_ERRORLO_STAT；bit0=CBOOT 状态（0x20 边沿事件）。
- 0x10：bit0=USB 在线（irq_handler：0->1 发 0x15，1->0 发 0x16）；bit3==0 判 VOUT UVLO(0x21)；
  [5:0] 全 1 判 VIN have problem；get_int_stat(index 0..5) 分别取 bit5..bit0（>=6 输出 0）。
- 0x13：bit6=TSHUT(0x24，携带 ADC ch8 的 u32)；bit1=VBUS OVP(0x19)。
- 0x01 bit5=VBAT OVP；0x02 bit4=IBAT OCP(v1/v2，v3 不判)；0x03 bit5=VUSB OVP；
  0x04 bit5=VWPC OVP；0x06 bit5=IBUS OCP；0x07 bit0=IBUS UCP；0x08 bit3=PMID2OUT OVP；
  0x09 bit3=PMID2OUT UVP。（U05/U07/U08/U12）

## 4. 阈值编码公式

通用：u32 整数；clamp 只有下限（除 bus-ovp 用 min/max 表）；位域 RMW：
reg=(reg&~mask)|((code<<shift)&mask)。读失败时多数路径把读值按 0 继续（建议重写改为失败即止）。

### 4.1 VBAT OVP / alarm（SC & SY；alarm 仅 SC）
    code = ((max(th,4450)-4450)/25) & 0x1F
    reg0x01 = (reg0x01 & 0x7F) | code          (th=bat_ovp_th)
    SC only: reg0x6C = (reg0x6C & 0x7F) | ((max(alarm,4450)-4450)/25 & 0x1F)

### 4.2 BUS OVP（reg0x05）
    m = chg_mode (+0xfc) ∈ {0,1,2}；th = bus_ovp_th[m]
    min[3]  = v3 ? {15000,7500,3750} : {14000,7000,3500}
    max[3]  = {22000,13300,5500}
    base[m] = min[m]
    step[3] = v3 ? {800,400,200} : {200,100,50}
    v = min(max(th,min[m]),max[m])
    code = (v - base[m]) / step[m]
    mask = v3 ? 0x3C : 0xFC
    reg0x05 = (reg0x05 & ~mask) | ((code<<2) & mask)
    DT 示例 21000/11000/6000：v1/2 code=35,40,50；v3 code=7,8,11

### 4.3 USB OVP（reg0x03[3:0]）/ WPC OVP（reg0x04[3:0]）
    USB: th=usb_ovp_th[chg_mode]；WPC: th=wpc_ovp_th
    SC:  if (v3 && th==7500) || (!v3 && th==6500) code=0xF;
         else code = (int)(th-11000)/1000;
    SY:  if (th==7500) code=0xF; else code=(int)(th-11000)/1000;
    reg = (reg & 0xF0) | (code & 0xF)
    边界：th<11000 时负数除法向零截断后回绕。例 v3+6500 -> -4 & 0xF = 0xC
    DT 示例 USB 21000/14000/6500：SC v1/2 -> 10,3,0xF；WPC 21000 -> 0xA
    （SY 用 7500 特殊值，不使用 6500；U16）

### 4.4 BUS OCP（reg0x06[4:0]）
    th=bus_ocp_th[chg_mode]
    SC v3: th=max(th,2100); code=(th-2100)/150
    SC v1/2: th=max(th,2500); code=(th-2500)/125
    SY: th=max(th,2100); code=(th-2100)/150
    reg0x06=(reg0x06&0xE0)|(code&0x1F)
    DT 5100/5850/5000：v1/2 -> 20,26,20；v3 -> 20,25,19

### 4.5 OUT OVP（reg0x05[1:0]）
    th=max(out_ovp_th,4800); code=((th-4800)/200)&3
    reg0x05=(reg0x05&0xFC)|code          (DT 5000 -> 1)

### 4.6 PMID2 UVP/OVP（仅 SC，reg0x09/0x08 低 3 位）
    UVP: v3: code = (th<8) ? 0 : 5; else th=max(th,100), code=((th-100)/50)&7
    reg0x09=(reg0x09&0xF8)|code
    v3 且 support_reverse_quick_charge：set_key(1)、写 0x84=3、set_key(0)，
      log "cp set vout2out uvp high: %d" (1)
    OVP: th=max(th,200); code=((th-200)/100)&7; reg0x08=(reg&0xF8)|code
    示例 uvp=100 -> v1/2 code 0，v3 code 5；ovp=600 -> code 4

### 4.7 FSW（reg0x0C）
    clamp [min,max]；val=(clamped-min)/step
    SC v1/2: [300,1075] step 25；reg0x0C=(reg0x0C&0x07)|((val&0x1F)<<3)
    SC v3:   [180,1080] step 60；reg0x0C=(reg0x0C&0x87)|((val&0xF)<<3)；init 写 0x42=0x82
    SY:      [300,1050] step 50；写同 4 位掩码 0x78（U16）
    读回：fsw = min + step * ((reg>>3)&(v3?0xF:0x1F))；SY 4 位。
    init 与 set_default_fsw 都写 600；读失败不写 out 并返回错误。
    /* U17：FSW 单位、阈值写后不回读 */

### 4.8 读回校验
- 阈值寄存器（0x01/0x03/0x04/0x05/0x06/0x08/0x09/0x0C/0x6C）写后不做读回。
- 有回读的路径：get_charge_enable(0x0B bit7)、get_ovpgate_status(0x0F bit7)、
  enable_ovpgate(0x0B bit3，10 次)、set_revchg(0x0E/0x0B 或 0x0E/0x0A，10 次)、
  sy6541_enable_charge(0xF6 必须 0x20)、dump 中的 reg0x0B bit3 与 ovpgate_en 比较。

## 5. ADC

- 调用 cp_get_adc_data(dev, ch, &out)：先读 0x15、0x16（仅日志）；再
  i2c_smbus_read_word_data(client, 0x17+2*ch)；读失败返回负，不写 out
  （日志 "i2c read word fail"、"adc read error"、"failed get ADC value"）。
- 字节交换：raw = ((w & 0xFF00FF00)>>8 | (w & 0x00FF00FF)<<8) & 0xFFFF。
  即 0x17 地址字节为高 8 位、下一个地址字节为低 8 位。
- 通道（BTF cp_adc_ch 名称顺序推断，U18）：0=IBUS,1=VBUS,2=VUSB,3=VWPC,4=VOUT,
  5=VBAT,6=IBAT,7=TBAT,8=TDIE。地址：ch0 0x17/0x18 ... ch7 0x25/0x26，ch8 0x27/0x28。
- SC 换算（输出 & 0xFFFF）：
  ch0: v3 ? (raw*0x753)/1000 : (raw*0x3D09)/10000
  ch1..3: (raw*0x271)/100
  ch4..5: (raw*0x7D)/100
  ch6: (raw*0xC35)/1000
  ch7: (raw*0x2626)/100000
  ch8: raw>>1
- SY 换算：ch0 (raw*0x2DC)/1000；ch1..3 (raw*0x2DC6)/10000；ch4..5 (raw*0x16)/100；
  ch6/ch7 无分支直接输出 raw；ch8 (raw*0x1EF)/1000 - 0x28（-40）；其余直接 raw。
- 单位（mA/mV/℃）待手册确认（U18）。
- 专用温度 ops：
  SC get_tdie：仅 v3；读 0x27(byte_h)/0x28(byte_l) 各 1B；*out = byte_l * 5；
    读失败 log "read tdie adc failed, ret=%d"；v!=3 时 *out=0；函数返回 0。
  SY get_tdie：读 0x23(byte_h)/0x24(byte_l)；*out = (0x24*0x1EF)/1000（无 -40）；
    返回错误码 OR。
  与通用 ADC ch8 口径不一致（U19）。

## 6. 模式、使能、初始化与电源管理

### 6.1 operation mode 表
| 入参 mode | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| work_mode 表（写 0x0E[2:0]） | 0 | 1 | 2 | 2 | 4 | 5 | 6 | 6 |
| chg_mode 表（+0xfc，阈值索引） | 0 | 1 | 2 | 2 | 0 | 1 | 2 | 2 |

语义（BTF platform_class_cp_mode 名称顺序推断，U03）：0=FORWARD_4_1,1=FORWARD_2_1,
2=FORWARD_1_1,3=RESERVED,4=REVERSE_1_4,5=REVERSE_1_2,6=REVERSE_1_1,7=RESERVED。
反向开启 set_mode(5)、退出 set_mode(1)。mode>7 -> log "operation mode error%d" + 返回 -1。

set_operation_mode(dev,mode)（SC）顺序：
1) 写 +0xfc=chg_mode[mode]，+0x100=work_mode[mode]；
2) reg0x01&=0x7F；vendor!=3: reg0x02|=0x80，reg0x02=(reg&0xF0)|4；
3) reg0x06&=0x7F；enable_busucp(dev,1)；reg0x08&=0x7F；reg0x09&=0x7F；
   reg0x6C&=0x7F；reg0x6D&=0x7F；
4) 写 0x01[4:0]（bat_ovp）；写 0x6C[4:0]（alarm）；
5) 写 0x05 bus OVP、0x03 USB OVP、0x06 bus OCP、0x04 WPC OVP、0x05[1:0] OUT OVP、
   0x09[2:0] PMID2 UVP（含 v3+reverse 的 key/0x84）、0x08[2:0] PMID2 OVP；
6) log "set operation mode %d reg %d work_mode %d"（log_tag, mode, work_mode 表值,
   *(u32*)(+0xfc)；字段名与值有歧义，U04）；
7) reg0x0E=(reg0x0E&0xF8)|work_mode[mode]；返回 0。
SY set_operation_mode 差异：不写 0x6C/0x6D/alarm/PMID2；reg0x02 先清 bits1:0 再写 bit2=1
（(reg&~0xC)|4）；写 0xF3 bit3（work_mode∈{1,2} 置、==0 清）；USB/WPC 特殊值用 7500；
bus OCP 用 2100/150；bus OVP 用 v3 表（15000/800）；无 vendor 分支；最后写 0x0E。

### 6.2 SC init_device（0x127c，最多 5 轮，读失败默认值在括号内）
1) 0x0E：读(8) 写 val|8；再读(0) 写 val&0x7F。（0x0E bit7 不清于 SY）
2) 循环（5 轮）：
   a 0x0B：读(0x38) 写 val|0x38；
   b 0x0D：读(0x28) 写 (val&0xC0)|(val&7)|0x28；
   c 0x07：读(0x10) 写 (val&0xCF)|0x10；
   d v!=3：0x7C 读(8) 写 val|8；0x0E 读(0) 写 val&~0x10；0x70 读(0) 写 val&~8；
   e 0x0C：读(3) 写 val|3；
   f 0x03：读(0) 写 val&0x7F；
   g 0x15：读(0) 写 val&~0x40；再读(0) 写 val&~0x01；
   h 0x16：依次清 0x7F、0x40、0x20、0x10、0x08，v!=3 再加 0x04、0x02，最后 0x01
     （每次读失败按 0）；
   i 0x15：读(0) 写 val&0x7F；
   j 0x6C 读原值写回；0x6D 读原值写回（读失败 log "failed to set alarm mask:%d"，
     错误计入 uVar3）；
   k uVar5=sc8581_set_operation_mode(dev,1)；
   l v==2：0x0F 读(0x20) 写 val|0x20；0x7C 读(1) 写 val|1；
   m fsw 配置：v3 -> max=0x438(1080),min=0xB4(180),step=0x3C(60)，写 0x42=0x82；
     v1/2 -> max=0x433(1075),min=0x12C(300),step=0x19(25)；
   n uVar1 = uVar3 | uVar1 | uVar5；set_fsw(dev,600)；若 (int)uVar1>=0 ->
     log "success to init CP device" 返回 0；否则重试；5 次后返回 uVar1。
   注：除 0x6C/0x6D 与 set_operation_mode 外，写错误不累积；读失败按默认值继续。
   ops_cp_device_init 返回该值；probe 失败时上报 MI 0x3b。

### 6.3 SY init_device（0x6e8c，无重试，void）
1) 0x0E：读(8) 写 val|8；
2) 0x0D：读(0x28) 写 (val&0xC0)|(val&7)|0x28；
3) 0x07：读(0x10) 写 (val&0xCF)|0x10；
4) 0x03：读(0x80) 写 val|0x80；
5) 0x15：读(0) 写 val&~0x40；再读(0) 写 val&~0x01；
6) 0x16：依次清 0x7F、0x40、0x20、0x10、0x08、0x01；
7) 0x15：读(0) 写 val&0x7F；
8) sy6541_set_operation_mode(dev,1)；
9) fsw：+0xd4/+0xd8 = 0x12C0000041A（max=0x41A=1050,min=0x12C=300），+0xdc=0x32(50)；
   sy6541_set_fsw(dev,600)；
10) 0xF6：读(0x20) 写 val|0x20；
11) log "success to init CP device"（err 级）。
不写 0x0B/0x0C/0x6C/0x6D/0x7C/0x70/0x0F/0x42。ops_cp_device_init 忽略返回值、恒返回 0。

### 6.4 使能/控制
- charge enable：SC 0x0B bit7；enable_charge(dev,en) RMW (reg&0x7F)|(en?0x80:0)，
  log "enable cp: %d"。SY：先读 0xF6，必须==0x20；否则 log
  "sy6541 enable_charge: val[%02x] is not 0x20" 并 sy6541_init_device(dev)（不写 charge），
  返回 0；读失败返回负；正常则 RMW 0x0B bit7。
- get_charge_enable：SC 0x0B bit7；SY 0x0A bit1。
- QB（仅 SC）：0x0B bit6；log "enable qb: %d"。
- acdrv_manual：0x0B bit5。wpcgate：0x0B bit4。
- busucp：0x07 bit7/1/3；en=1 依次清（3 次 RMW），en=0 依次置位。
- ovpgate（0x0B bit3）：enable_ovpgate(dev,en)：先写 +0x1ac=en；i2c_is_working==0 时
  msleep(30)；写 0x0B bit3；然后最多 10 次：读 0x0B，bit3==en 即 break；否则 log
  "count %d, ovpgate_en %d, penable %d"，重读重写，msleep(10)；结束 log "enable %d"。
  读失败时可能误判（U20）。ops_cp_enable_ovpgate_with_check(type,en,dev)：静态 32 位
  bitmap 与 flag。en=0：bitmap|=1<<(type&0x1F)，flag==0 直接返回；en=1：
  bitmap&=~(1<<(type&0x1F))，若 (bitmap!=0)==(flag==0) 直接返回；否则 flag=en 并
  enable_ovpgate(dev,en)。返回 0。
  get_ovpgate_status(out,dev)：读 0x0F，成功 *out=(val>>7)&1，失败返回错误码。
- set_rcp：SC 0x40 bit7 / SY 0x25 bit7；en=1 置位、en=0 清除（U21：细节/日志）
- set_key（仅 SC）：读 0x76 bit0 判断；不匹配时最多 10 轮写 0x76 序列
  0x44,0x41,0x47,0x41,0x4D,0x41（每次写失败 log）；匹配则 log "enter key mode"/
  "exit key mode"。
- set_mode(mode,dev)、get_mode(out,dev)（读 0x0E&7）；device_init：SC 返回 init 结果，
  SY 恒 0；enable_adc(en,dev)：RMW 0x15 bit7=en，返回 0；get_bypass_support(out)：
  *out=1（常数）；dump_register(dev)；get_chip_vendor(out,dev)：*out=+0x104；
  set_adjustadble_timeout(param,dev)：SC 写 0x0D=param，SY (reg&0xC0)|(param&0x3F)；
  get_int_stat(index,out,dev)：0x10 bit(5-index)，>=6 输出 0；
  get_errorhl_stat(out,dev)：0x0A bit4->1，bit3->2，否则 0（U05/U06）；
  set_fsw/get_fsw/get_fsw_step/set_default_fsw：见 4.7、第 8 节；
  enable_qb(SC)；set_pmid2outuvp_th(SC)；get_tdie(见 5)；set_revchg(6.5)。

### 6.5 反向充电 set_revchg
- SC（0x5c44）：en=0：enable_charge(0)、enable_qb(0)、set_mode(1)；验证 0x0E&7==1 且
  0x0B bit7==0。en=1：set_mode(5)、enable_ovpgate(1)；验证 0x0B bit3!=0 且 0x0E&7==5。
  成功返回 0；否则 log "failed set revchg, retry: %d"，__const_udelay(0x418958) ×20，
  最多 10 次，失败返回 0xFFFFFFFF。验证时 log "cp mode: %d, charging_enable: %d" 或
  "cp mode: %d, ovpgate_enable status: %d"。
- SY（0x5fe4）：en=0：清 0x0B bit6；sy6541_enable_charge(0)；清 0x0B bit5；set_mode(1)；
  验证 0x0E&7==1 且 0x0A bit1==0。en=1：置 0x0B bit6；set_mode(5)；enable_ovpgate(1)；
  置 0x0B bit5；验证 0x0B bit3!=0 且 0x0E&7==5。重试/返回同 SC（10 次、20×udelay）。
  （U10：udelay 的实际时长需换算）
- 无独立 master-slave 协议、无双泵协同；仅 ic_role 影响 log_tag、debugfs 组名、
  nlpm GPIO 是否初始化、ops 注册 role 与日志头 "1" 后缀。多片设备是两个独立实例，
  但共享模块级静态变量（见 13.2/U12）。

## 7. 中断、异常判定与事件

### 7.1 ISR / 工作队列

- sc8581_int_isr@0x2cd8（SY：sy6541_int_isr@0x75f4）：log "sc8581_int_isr"（带 log_tag）；
  pm_wakeup_dev_event(dev, 500, 1)；queue_delayed_work_on(0x20, system_wq, &work, 0)；
  return 1（IRQ_HANDLED）。硬中断内不做 I2C。
  /* U10：0x20（WORK_CPU_UNBOUND?）、500ms；U09：dev/name 细节 */
- sc8581_irq_handler@0x11ac（SY：sy6541_irq_handler@0x7520）：参数是 work 指针
  （dev+0x118），通过容器偏移回推 dev。
  1) 读 reg0x10。与静态 last_usb_present（SC .bss+0x10 / SY .bss+0x20）的 bit0 比较：
     0->1 发 0x15、1->0 发 0x16，mca_event_block_notify(3,event,0)，更新静态值。
     读失败（负）：按 0 处理；若旧值为 1 则发 0x16 并置 0。
  2) log "handler"（sc8581_irq_handler 0x8d5 / SY 对应行）。
  3) 若 dev->i2c_is_working（+0x1ad）!=0：调用 dump_important_regs(dev)。
  实际状态检测与事件上报在 dump 中进行。
- 静态变量（模块单例，跨实例共享）：last_usb_present（SC .bss+0x10 / SY +0x20）、
  cp_cboot_short（SC .bss+0x14 / SY +0x24）、ovp_type（SC .bss+0x18 / SY +0x1c）、
  ovp_enable_flag（SC .data+0x310 / SY +0x314）、reg_info_0/1（见第 9 节）。
  /* U12：代码事实；系统是否实例化多片未确认 */

### 7.2 dump_important_regs（SC 0x1d80 / SY 0x82a4）

- 读 i2c block：SMBus read_i2c_block_data(client, 0x00, 16) 与 (0x10, 16)；
  SC 再读 block (0x6E, 4)；SY 读 (0x6E, 1)。
  单次读失败：log "I2C SMBus read failed, ret=%d" 或 "null pointer read" /
  "dump registers failed, base_addr: 0x%02X"（base 0），缓冲清零后继续。
- 打印两行（每行 8 个 [0x%02X]=0x%02X），日志名 sc8581_dump_important_regs /
  sy6541_dump_important_regs，带 log_tag。
- ovpgate 校验：若 (reg0x0B >> 3 & 1) != dev->ovpgate_en（+0x1ac）：log
  "set cp ovpgate not effective, repeat set ovpgate"，并 enable_ovpgate(dev, ovpgate_en)。
- 正常出口：若 reg0x0A bit1 == 1：直接 return（不做异常判断）。
- 异常判断（reg0x0A bit1 == 0）：log "cp switching stop, enter abnormal charging judge"，
  然后按下列顺序（读两行 buf 中对应字节）：
  1) 0x10 bit3 == 0：log "VOUT UVLO"，事件 0x21。
  2) (0x10 & 0x3F) == 0x3F：log "VIN have problem"；在此块内：
     - 0x0A bit4：log "VBUS_ERRORHI_STAT"；
     - 0x0A bit3：log "VBUS_ERRORLO_STAT"；
     - 0x0A bit0：与静态 cp_cboot_short 比较：
       bit0==1 且旧==0 -> 旧=1，log "CBOOT SHORT/OPEN 111"，事件 0x20；
       bit0==0 且旧==1 -> 旧=0，log "CBOOT SHORT/OPEN 000"，事件 0x20；
       否则无事件。
  3) 无论是否进入 VIN 块，紧接着检查（每项命中即上报）：
     0x01 bit5 -> log "VBAT_OVP" + 事件 0x18
     0x02 bit4（仅 SC vendor!=3）-> "IBAT_OCP" + 0x1D
     0x03 bit5 -> "VUSB_OVP" + 0x17
     0x04 bit5 -> "VWPC_OVP" + 0x1A
     0x06 bit5 -> "IBUS_OCP" + 0x1E
     0x07 bit0 -> "IBUS_UCP" + 0x1F
     0x08 bit3（仅 SC）-> "PMID2OUT_OVP" + 0x1B
     0x09 bit3（仅 SC）-> "PMID2OUT_UVP" + 0x1C
     0x0A bit7 -> "POR_FLAG" + 0x22
     0x13 bit6 -> "TSHUT" + 读 cp_get_adc_data(dev,8,&u32tmp)（u32 局部初 0）+
                  事件 0x24，data=&u32tmp
     0x13 bit1 -> "vbus ovp" + 0x19
- 所有事件均为 mca_event_block_notify(3, event, data)（data 一般为 0；TSHUT 为 4B 温度）。
- 无任何清除寄存器的动作、无事件去重（除 CBOOT 边沿）；每次中断/每次 dump 会重复
  上报同一故障，直到状态位消失。/* U25 */
- 读失败时：buf 为 0 -> 0x0A bit1=0 会进入异常判断，并可能误报 VIN/VOUT 等事件
  （0x10 bit3==0 将触发 VOUT UVLO）。/* U26（风险，代码确认） */
- SY dump 与 SC 相同，但不判 0x02 bit4、0x08 bit3、0x09 bit3；日志前缀 [cp_sy6541]。
- 异常判定在 work 上下文执行；gpio 中断仅用于唤醒/排队。

### 7.3 事件表（代码直接使用数字）

| 值 | 推断名称 | 触发条件（寄存器/位） | 附加数据 |
|---|---|---|---|
| 0x15 | CP_VUSB_INSERT | 0x10 bit0：0->1（irq_handler） | 0 |
| 0x16 | CP_VUSB_OUT | 0x10 bit0：1->0（irq_handler）；读失败且旧值=1 也发 | 0 |
| 0x17 | CP_VUSB_OVP | 0x03 bit5 | 0 |
| 0x18 | CP_VBAT_OVP | 0x01 bit5 | 0 |
| 0x19 | CP_VBUS_OVP | 0x13 bit1（日志 "vbus ovp"） | 0 |
| 0x1A | CP_VWPC_OVP | 0x04 bit5 | 0 |
| 0x1B | CP_PMID2OUT_OVP | 0x08 bit3（仅 SC） | 0 |
| 0x1C | CP_PMID2OUT_UVP | 0x09 bit3（仅 SC） | 0 |
| 0x1D | CP_IBAT_OCP | 0x02 bit4（仅 SC vendor!=3） | 0 |
| 0x1E | CP_IBUS_OCP | 0x06 bit5 | 0 |
| 0x1F | CP_IBUS_UCP | 0x07 bit0 | 0 |
| 0x20 | CP_CBOOT_FAIL | VIN problem 且 0x0A bit0 翻转 | 0（推断，U25） |
| 0x21 | CP_VOUT_UVLO | 0x10 bit3==0 | 0 |
| 0x22 | CP_POR_FLAG | 0x0A bit7 | 0 |
| 0x23 | CP_IIC_ERROR | probe 中 is_sy6541_cp 5 次读 0x6E 失败 | 0 |
| 0x24 | CP_TSHUT_FLAG | 0x13 bit6 | u32 ADC ch8 指针 |
| 0x25 | CP_NEW_MODE | 驱动未使用 | - |

- 值到名称的映射由 mca_event.ko BTF 枚举（MCA_EVENT_BEGIN=0）顺序推断；按 0 开始数，
  CP_VUSB_INSERT 得到 0x16，而代码用 0x15，说明枚举起点/隐藏项存在疑问；因此名称仅为
  推定（U02）。驱动代码与日志可确定的语义如上表“触发条件”。/* 除 0x23 外事件名只影响
  读代码，不影响行为 */
- 事件名可能因 mca_event.ko 版本而变，重写时若保留 MCA 应直接引用其头文件的枚举符号，
  勿再写裸数字。

## 8. MCA 外部接口与 ops 表

### 8.1 可观测的外部调用与原型（由调用点反推）

| 符号 | 本驱动调用形式 | 说明 |
|---|---|---|
| mca_get_hwid_info | (void) -> struct mca_hwid* | 取平台 HWID（2.2） |
| mca_parse_dts_u32 | (np, name, &out, defval) | 7 次：ic_role、bat-ovp、alarm、wpc、out、pmid2-uvp、pmid2-ovp |
| mca_parse_dts_u32_array | (np, name, arr, 3) | 3 次：bus-ovp、usb-ovp、bus-ocp；无缺省 |
| mca_debugfs_create_group | (name, tbl, 3, dev) | 组名含 role 后缀 |
| platform_class_cp_register_ops | (ic_role, ops, dev) | role 传 0/1 |
| mca_log_charge_log_register | (5, log_ops, dev) | 两个变体都传 5 |
| mca_event_block_notify | (3, event, data) | 第一参数恒 3 |
| mca_charge_mievent_report | (0x3b, &local_40, 2) | 仅 probe 失败路径；local=0 |
| __mca_log_debug/info/err | 变参格式串 | 日志宏；前缀/等级由 mca_log 决定 |

语义推断（均 U02）：mca_event_block_notify 第一参数疑为 block/channel id；
platform_class_cp_register_ops 第一参数为 role；mca_log_charge_log_register 的 5 疑为
CP_MASTER_IC 日志列；mca_charge_mievent_report 的 0x3b 疑为 CP 缺失（2B 数据）。
mca_parse_dts_* 的默认语义（属性不存在写缺省值；数组不写）由调用方行为直接确认。
/* U15：np 的来源偏移；重写用标准 of_property_read_* 等价实现 */

### 8.2 platform_class_cp_ops 50 槽（字段名顺序来自 BTF；SC=35 项，SY=31 项）

| # | 字段（推断名） | SC 实现@地址 | SY 实现@地址 |
|---|---|---|---|
| 0 | cp_set_enable | ops_cp_enable_charge@0x3fb8 | ops_cp_enable_charge@0x3fe8 |
| 1 | cp_get_enabled | ops_cp_get_charge_enable@0x4044 | ops_cp_get_charge_enable@0x40e4 |
| 2 | cp_set_present | — | — |
| 3 | cp_get_present | ops_cp_get_present@0x4184 | ops_cp_get_present@0x419c |
| 4 | cp_get_vbus_present | — | — |
| 5 | cp_get_battery_voltage | ops_cp_get_vbatt@0x41b4 | ops_cp_get_vbatt@0x41e0 |
| 6 | cp_get_battery_current | ops_cp_get_ibatt@0x420c | — |
| 7 | cp_get_battery_temperature | ops_cp_get_battery_temmperature@0x4238 | — |
| 8 | cp_get_battery_present | ops_cp_get_battery_present@0x4264 | ops_cp_get_battery_present@0x42dc |
| 9 | cp_get_bus_voltage | ops_cp_get_vbus@0x4354 | ops_cp_get_vbus@0x4380 |
| 10 | cp_get_bus_current | ops_cp_get_ibus@0x43ac | ops_cp_get_ibus@0x43d8 |
| 11 | cp_get_bus_temperature | — | — |
| 12 | cp_get_die_temperature | — | — |
| 13 | cp_get_alarm_status | — | — |
| 14 | cp_get_fault_status | — | — |
| 15 | cp_get_bus_error_status | — | — |
| 16 | cp_get_reg_status | — | — |
| 17 | cp_enable_wpcgate | ops_cp_enable_wpcgate@0x4404 | ops_cp_enable_wpcgate@0x44ac |
| 18 | cp_enable_ovpgate | ops_cp_enable_ovpgate@0x4554 | ops_cp_enable_ovpgate@0x4584 |
| 19 | cp_enable_ovpgate_with_check | ops_cp_enable_ovpgate_with_check@0x45b4 | @0x4638 |
| 20 | cp_get_ovpgate_status | ops_cp_get_ovpgate_status@0x46bc | @0x47b4 |
| 21 | cp_get_usb_voltage | ops_cp_get_vusb@0x48ac | @0x48d8 |
| 22 | cp_set_busovp | — | — |
| 23 | cp_set_mode | ops_cp_set_mode@0x4904 | @0x4960 |
| 24 | cp_get_mode | ops_cp_get_mode@0x49bc | @0x4a78 |
| 25 | cp_device_init | ops_cp_device_init@0x4b34 | @0x4b8c |
| 26 | cp_enable_adc | ops_cp_enable_adc@0x4bb4 | @0x4c5c |
| 27 | cp_get_bypass_support | ops_cp_get_bypass_support@0x4d04 | @0x4d4c |
| 28 | cp_dump_register | ops_cp_dump_register@0x4d94 | @0x4db8 |
| 29 | cp_get_chip_vendor | ops_cp_get_chip_vendor@0x4ddc | @0x4e20 |
| 30 | cp_enable_acdrv_manual | ops_enable_acdrv_manual@0x4e64 | @0x4f0c |
| 31 | cp_set_adjustadble_timeout | ops_cp_set_adjustadble_timeout@0x4fb4 | @0x5048 |
| 32 | cp_get_int_stat | ops_cp_get_int_stat@0x50ec | @0x521c |
| 33 | cp_get_errorhl_stat | ops_cp_get_errorhl_stat@0x534c | @0x5424 |
| 34 | cp_enable_busucp | ops_cp_enable_busucp@0x54fc | @0x552c |
| 35 | cp_set_fsw | ops_cp_set_fsw@0x555c | @0x558c |
| 36 | cp_set_default_fsw | ops_cp_set_default_fsw@0x55bc | @0x55e4 |
| 37 | cp_get_fsw | ops_cp_get_fsw@0x560c | @0x5708 |
| 38 | cp_get_fsw_step | ops_cp_get_fsw_step@0x57b8 | @0x57d8 |
| 39 | cp_get_tdie | ops_cp_get_tdie@0x57f8 | @0x592c |
| 40 | cp_set_qb | ops_cp_enable_qb@0x5a3c | — |
| 41 | cp_set_pmid2outuvp_th | ops_cp_set_pmid2outuvp_th@0x5a6c | — |
| 42 | cp_set_rcp | ops_cp_set_rcp@0x5a9c | @0x5b70 |
| 43 | cp_set_revchg | ops_cp_set_revchg@0x5c44 | @0x5fe4 |
| 44 | cp_set_reverse_chg_config | — | — |
| 45 | cp_get_probe_status | — | — |
| 46 | cp_set_manual_revchg_mode | — | — |
| 47 | cp_set_cp_reverse_mode | — | — |
| 48 | cp_enable_vbus_errorhi | — | — |
| 49 | cp_enable_vbus_errorlo | — | — |

- 槽 0..49 的字段名顺序由 BTF 字符串顺序 + .data 重定位槽位与函数行为共同推断；
  仍未对照 mca_platform_cp_class 头文件（U03）。
- 回调参数约定（反汇编确认）：
  - set 类：(value, dev)：enable_charge(en,dev)、set_mode(mode,dev)、set_fsw(fsw,dev)、
    set_adjustadble_timeout(param,dev)、set_pmid2outuvp_th(th,dev)、set_rcp(en,dev)、
    set_revchg(en,dev)、enable_busucp(en,dev)、enable_wpcgate(en,dev) 等。
  - get 类：(out, dev)：get_charge_enable、get_present、get_vbatt、get_ibatt、
    get_battery_temmperature、get_battery_present、get_vbus、get_ibus、get_mode、
    get_ovpgate_status、get_chip_vendor、get_fsw、get_tdie、get_errorhl_stat 等。
  - 特例：ops_cp_dump_register(dev) 1 参数；ops_cp_set_default_fsw(dev) 1 参数；
    ops_cp_get_bypass_support(out) 1 参数；ops_cp_get_fsw_step(out, dev)（dev 可为 NULL）；
    ops_cp_device_init(dummy, dev)；ops_cp_get_int_stat(index, out, dev) 3 参数；
    ops_cp_enable_ovpgate_with_check(type, en, dev) 3 参数。
  - ops_cp_enable_charge：SC 忽略内部错误返回 0；SY 返回底层错误码（0/负），并在失败时
    log "failed enable cp charge"。
- get_present：*out=chip_ok(+0xe0)，恒返回 0。
- get_battery_present：读 0x10 bit3（具体极性与返回码未逐行确认，U06）。
- get_tdie 详见 5.2；set_rcp 详见 6.4；set_revchg 详见 6.5。

### 8.3 log ops（struct mca_log_charge_log_ops，2 槽）

- SC：g_sc8581_log_ops @ .data+0x300：+0 dump_log_head=sc8581_dump_log_head@0x669c，
  +8 dump_log_context=sc8581_dump_log_context@0x66e8。
- SY：g_sy6541_log_ops @ .data+0x508：0x8d8c / 0x8dd8。
- head：
  role==0（ic_role!=1）："cp_vusb cp_vbus cp_ibus cp_ibat cp_vbat cp_vout "
  role==1：            "cp_vusb1 cp_vbus1 cp_ibus1 cp_ibat1 cp_vbat1 cp_vout1 "
  SC 与 SY 的 head 字符串相同。
- context（参数表最后一个为 dev 指针，按其 +0x114 判 role）：
  SC 顺序：ch2(vusb)、ch1(vbus)、ch0(ibus)、ch6(ibat)、ch5(vbat)、ch4(vout)；
  role==0 格式 "%-8u"×6，role==1 格式 "%-9u"×6；dev/数据为 NULL 时输出 6 个 "-1"
  （"%-8d"×6）。ADC 读失败时对应局部值保持 0。
  SY 顺序：ch2、ch1、ch0、ch5、ch4（**缺少 IBAT 一列**），格式 5 列 "%-8u"/"%-9u"，
  与 head 的 6 列不一致（U23）。
- 日志 id 5 与这些列在框架中的使用方式由 mca_log.ko / 上层决定（U02）。

## 9. debugfs 用户态节点

### 9.1 节点与属性表

- 本模块不创建 sysfs/proc 节点，唯一用户态接口是 debugfs 组，通过
  mca_debugfs_create_group(name, tbl, 3, dev) 创建；实际 debugfs 父目录/完整路径由
  mca_sysfs 模块决定（U24）。组名：
  SC：ic_role==1 -> "sc85xx_01"，否则 "sc85xx_00"；
  SY：ic_role==1 -> "sy6541_01"，否则 "sy6541_00"。
- 属性表：SC cp_debugfs_field_tbl @ .data+0x0；SY cp_sy6541_debugfs_field_tbl @ .data+0x318。
  表项 32B（.data 重定位确认）：+0 属性名指针、+8 mode(u32)、+0xc field id(u32)、
  +0x10 show 指针、+0x18 store 指针。
  属性：address（id=0，mode 0x1B4=0664）、count（id=1，0x1B4=0664）、
        data（id=2，0x180=0600）。
- 全局状态（模块级，跨实例共享，U12）：SC reg_info_0 @ .bss+0x0、reg_info_1 @ .bss+0x8；
  SY reg_info_0 @ .bss+0x4、reg_info_1 @ .bss+0xc。probe 后置为 0 和 1。
  reg_info_0 = 起始寄存器地址；reg_info_1 = 读取数量。
- show 原型（实际参数布局）：show(attr*, buf*)，attr[0]=表项（+0xc id），attr[1]=dev
  （sc8581_device*，*dev=i2c_client*）；buf 为框架输出缓冲。
  store 原型：store(attr*, buf*, count)，同样布局，返回 count。

### 9.2 show 行为（SC @0x4，SY @0x230，各 552B）

- 检查 attr[0]、attr[1] 非 NULL；否则 log "null pointer show"（err 级）并返回 0。
- id==0（address）：scnprintf(buf, 0x1000, "%02x
", reg_info_0)，返回其返回值。
- id==1（count）：scnprintf(buf, 0x1000, "%x
", reg_info_1)。
- id==2（data）：仅当 reg_info_1 > 0 时循环 i=0..reg_info_1-1：
  - 读 i2c_smbus_read_byte_data(client, reg_info_0 + i)；
    失败：log "i2c read byte fail: can't read from reg 0x%02X, errcode=%d"
    （"cp_read_byte"，SC 行号 0x4c / SY 0x4b），并保留上一次成功的值（初 0）；
  - 每项 scnprintf(600B 栈缓冲 tmp, "%02x: %02x
", reg_info_0+i, 值)；
  - 将 tmp 追加到 buf 末尾（strnlen(buf, SIZE_MAX) + strnlen(tmp) + memcpy），
    累计返回长度。
  - **无输出缓冲容量检查**；buf 长度由调用框架提供，追加基于 strnlen，若框架缓冲
    小于实际输出可能越界（有 fortify 检查但仅对 tmp 的 600B strnlen 有 panic 判断）。
    （代码事实，风险）
- 其他 id：返回 0；空指针返回 0。
- 输出格式示例（address 从 0x00、count 1 时）：
  data 显示 "00: 0x3f
"（小写两位十六进制）。/* 与框架调用约定一致 */

### 9.3 store 行为（SC @0x45c，SY @0x5a0，各 320B）

- 检查 attr[0]、attr[1] 非 NULL；否则 log "null pointer store"（err 级），返回原
  count（不报错）。
- kstrtoint(buf, 16, &val)：严格十六进制，失败返回 -EINVAL（0xffffffffffffffea）。
- id==2（data）：i2c_smbus_write_byte_data(client, (u8)reg_info_0, val)
  —— **无寄存器范围检查、无白名单、val 截断为 u8**；写失败仅 log
  "i2c write byte fail: can't write to reg 0x%02X, errcode=%d"；成功或失败都返回 count。
- id==1（count）：若 val < 0x43（67）：记 old = (reg_info_1 < 1)；reg_info_1 = val；
  若 old 为真则 reg_info_1 = 1（即首次写入时 v=0 被抬到 1，之后旧值>=1 时 v=0 会保留 0）；
  若 val >= 0x43：reg_info_1 = 0x42（66）。val 为负时（kstrtoint 可解 "-x"）会被存为负，
  show 时 0<reg_info_1 为假而不输出。返回 count。
- id==0（address）：reg_info_0 = val（int，无范围检查）；返回 count。
- 其他 id：无动作，返回 count。
- 安全风险（已确认）：任意 I2C 寄存器写（可作为芯片测试/破坏途径）、地址可任意
  （包括超过 0xFF 后截断？reg_info_0 为 int，传给 i2c 时低 8 位）、无锁、
  全局状态。重写建议默认只读，写路径需编译开关/白名单+范围限制。
  /* U25（count=0/地址上限等边界）；U24（挂载路径） */

### 9.4 并发/生命周期

- debugfs show/store 与 work（dump）、probe/suspend 可并发访问 I2C；没有任何锁或
  cancel 机制。remove 不删除 debugfs 组，show/store 可能在 remove 后访问已释放的
  sc8581_device（use-after-free 风险，取决于 mca_sysfs 是否自动清理；U13/U24）。
- I2C 访问均由 i2c_smbus_* 直接完成，无 timeout 封装。

## 10. 日志字符串与格式

说明：格式串前缀为 "[cp_sc8581]" 或 "[cp_sy6541]"，多数带 "%s:%d "（%s=函数名字符串，
%d=源行号常量）。下面按类别给出全部模板（SC/SY 重复的只列一次；源行号随代码版本，
重写无需保留）。完整原文见 meta/sc8581_sy6541.strings.txt。

### 10.1 I2C/ADC 工具层
- i2c read byte fail: can't read from reg 0x%02X, errcode=%d（"cp_read_byte"，SC 0x4c/SY 0x4b）
- i2c write byte fail: can't write to reg 0x%02X, errcode=%d（"cp_write_byte"，SC 0x5b/SY 0x59）
- i2c read word fail: can't read from reg 0x%02X, errcode=%d（"cp_read_word"，SC 0x31/SY 0x2e）
- null pointer read（"cp_read_i2c_block_data"，行 0x88）
- I2C SMBus read failed, ret=%d（同上，0x8e）
- dump registers failed, base_addr: 0x%02X（"sc8581_dump_important_regs" 0x639 /
  "sy6541_dump_important_regs" 0x484）
- adc read error（"sc8581_get_adc_data" 0x333 / "sy6541_get_adc_data" 0x22f）
- %s failed get ADC value（"cp_get_adc_data"，SC 0x6eb / SY 0x504）
- read tdie adc failed, ret=%d（"sc8581_get_tdie" 0x585，SY 对应）
- can't read from reg 0x%02X, errcode=%d（debugfs show 复用 i2c read 日志）

### 10.2 probe / 识别 / 生命周期
- get hwid info failed（"mca_cp_is_en_buck_project_hwid" 0x997）
- normal CP addr / adjust en buck CP addr（"sc8581_probe" 0x9b4 / 0x9b1）
- device tree info missing（"sc8581_parse_dt" 0x8ec）
- failed to parse DTS（"sc8581_probe" 0x9bc）
- failed to parse irq_gpio；failed to parse  sc858_nlpm_gpio（注意两个空格）；
  unable to request nlpm gpio [%d]；unable to set direction for nlpm gpio[%d]
- failed to read sy6541 device id, retry count = %d；failed to detect sy6541 device. retry %d times（is_sy6541_cp）
- start sy6541 probe；failed to sy6541 cp
- failed to read device id, retry count = %d；failed to detect CP device. retry %d times
- sucess read device id = %x（原文拼写 sucess）；device_id is invalid；failed to detect device
- failed to master request gpio；failed to master get gpio_irq；failed to master request irq；
  failed to int irq
- failed to init sc8581；failed to init cp init device（如存在，按 strings 原文）
- failed set cp charge mode；failed to get div_mode；failed enable cp charge；
  failed get enable cp charge status ret =%d
- failed to disable ADC；unable to reset adc and nlpm fail；sc8581 shutdown!
- sc8581 suspend!；sc8581 i2c complete!
- sc8581_int_isr；sy6541_int_isr；handler
- probe success %d（实参 0）
- success to init CP device（init_device 成功，err 级日志）
- failed to set alarm mask:%d（init_device 中 0x6C/0x6D 读写失败）
- sy6541 enable_charge: val[%02x] is not 0x20

### 10.3 模式 / 阈值 / FSW / 控制
- operation mode error%d；set operation mode %d reg %d work_mode %d
- threshold= %d, min = %d, max =%d（bus OVP clamp 调试）
- bus_ovpth= %d, val = %d；chip_vendor =%x no valid
- fsw: %d, val: %d
- bus_ovp [%d,%d,%d]；usb_ovp [%d,%d,%d]；bus_ocp [%d,%d,%d]（DT 解析日志）
- failed get enable cp charge status ret =%d
- enable cp: %d；enable qb: %d；enable %d（enable_ovpgate）
- count %d, ovpgate_en %d, penable %d
- ovpgate_status SC8581_REG_0B=0x%x；ovpgate_status SY6541_REG_0B=0x%x
- ovpgate_status SC8581_REG_0F=0x%x；ovpgate_status SY6541_REG_0F=0x%x
- get ovpgate enable fail；get ovpgate status fail；failed get cp ovpgate status
- set cp ovpgate not effective, repeat set ovpgate
- cp set vout2out uvp high: %d（实参 1）
- enter key mode；exit key mode；register 0x76 = 0x%x
- disable rcp: %d
- failed set revchg, retry: %d；cp mode: %d, charging_enable: %d；
  cp mode: %d, ovpgate_enable status: %d
- get mode 相关：get operation mode fail；failed to get div_mode

### 10.4 ADC
- adc channel = %d；SC8581_REG_15 = %d；SC8581_REG_16 = %d；
  SY6541_REG_15 = %d；SY6541_REG_16 = %d
- adc channel = %d, val = 0x%04x（SY 成功路径）
- channel %d adc %x, result: %d（debug，SC 0x35d / SY 0x24f）

### 10.5 dump / 异常
- cp switching stop, enter abnormal charging judge
- VOUT UVLO；VIN have problem；VBUS_ERRORHI_STAT；VBUS_ERRORLO_STAT；
  CBOOT SHORT/OPEN 111；CBOOT SHORT/OPEN 000
- VBAT_OVP；IBAT_OCP；VUSB_OVP；VWPC_OVP；IBUS_OCP；IBUS_UCP；
  PMID2OUT_OVP；PMID2OUT_UVP；POR_FLAG；TSHUT；vbus ovp
- handler；sc8581_upcall?（无，不写）

### 10.6 debugfs
- null pointer show；null pointer store
- 其他同 10.1（i2c read/write byte fail）

### 10.7 log ops（head/context）
- head 字符串（6 列，带尾空格）：
  "cp_vusb cp_vbus cp_ibus cp_ibat cp_vbat cp_vout "；
  role==1 时各列加后缀 1："cp_vusb1 cp_vbus1 cp_ibus1 cp_ibat1 cp_vbat1 cp_vout1 "
- 数据格式：SC 6 列（vusb,vbus,ibus,ibat,vbat,vout），
  role==0 "%-8u"×6 或 NULL 时 "%-8d"×6（-1）；role==1 "%-9u"×6。
  SY 5 列（缺 ibat）：ch2,ch1,ch0,ch5,ch4，格式 "%-8u"×5 / "%-9u"×5（与 head 不对齐，U23）。

### 10.8 事件 API（无日志文本，仅调用）
- mca_event_block_notify(3, event, data)：见第 7 节。
- mca_charge_mievent_report(0x3b, &local_40, 2)：probe 失败。

## 11. UNVERIFIED 汇总（U01–U29）

说明：共 29 项；正文按相同编号以 (Uxx) 或 /* Uxx ... */ 引用；本表为完整定义。
HAL/用户态待核对项 H1–H10 单列于第 13 节，不计入 29 项。

| 编号 | 未确认内容 | 依据 / 影响 | 复核建议 |
|---|---|---|---|
| U01 | 寄存器官方位名与定义：未用位、0x42/0x70/0x7C/0x84/0x40/0x25/0xF3/0xF6/0x0F bit5、0x0E bit3/4/7、0x15 bit6/0、0x16 各位、0x76 key 机制；sc8581_device 未用字段(+0x28 块、+0x90、+0x108、+0x10c、+0x110) | 仅驱动读写行为 + BTF，无器件手册/原厂源码 | 查 SC8581/SC8585/SY6541 datasheet 或供应商驱动 |
| U02 | MCA 语义：event 值↔名称（按 BTF 枚举 0 起计数，CP_VUSB_INSERT 得 0x16 而代码用 0x15，存在 1 偏移疑点）；mca_event_block_notify 第一参数 3；mca_log_charge_log_register 参数 5（slave 也传 5）；mca_charge_mievent_report 的 0x3b、2B 数据；ops 50 槽字段名 | 名称/参数由枚举顺序与调用点推断；影响重写时的事件号/注册/日志列 | 反汇编 mca_event.ko、mca_log.ko、mca_charge_mievent.ko、mca_platform_cp_class.ko；查其头文件 |
| U03 | platform_class_cp_mode 枚举数值（0=FORWARD_4_1…7=RESERVED）与 50 槽字段名→槽号顺序 | BTF 字符串顺序推断；代码只写数值 0..7、槽位与 .data 重定位吻合 | 查 mca_platform_cp_class 头/BTF 枚举值；逐项对照 |
| U04 | +0xfc 与 +0x100 的命名/日志字段歧义：+0xfc 存 chg_mode 表但日志称 work_mode；+0x100 存 work_mode 表 | 代码直接写入值与日志实参；仅命名问题，数值已确认 | 重写时改名（chg_mode_idx / work_mode_reg） |
| U05 | cp_get_int_stat(index) 0..5 的业务含义与框架期望返回值 | 仅知 index 0..5 → 0x10 bit5..bit0，>=6 输出 0 | 查框架/原厂接口文档 |
| U06 | cp_get_errorhl_stat 的 1/2 与 HIGH/LOW 对应；cp_get_battery_present 读 0x10 bit3 的极性与输出约定 | 代码 1=bit4、2=bit3；battery_present 仅读到 bit3，极性未逐行确认 | 复核 2413 行附近伪代码及框架定义 |
| U07 | 0x10 位定义（bit0 USB 在线、bit3 VOUT UVLO、[5:0] VIN）与 0x07 各控制位的硬件含义 | 仅按驱动使用；名称来自日志/功能 | 查手册 |
| U08 | 0x0A bit1 正常判据、bit0 CBOOT；0x01 bit5、0x02 bit4、0x03 bit5、0x04 bit5、0x06 bit5、0x07 bit0、0x08/0x09 bit3 的硬件故障位定义/极性 | 事件触发条件按 dump 代码；无手册对照 | 查手册并在台架注入故障验证 |
| U09 | GPIO/IRQ 名称字符串取 dev->init_name 或 kobject.name 的选择；dev->init_name 在自定义 device 下的可用性 | 反汇编内联；非功能关键 | 用标准 devm_gpio_request_one/request_threaded_irq 名称重写 |
| U10 | queue_delayed_work_on(0x20, ...) 的 0x20 含义；pm_wakeup_dev_event(dev,500,1) 的时间单位；__const_udelay(0x418958)×20 的实际延时 | 反汇编常量，未换算 | 按内核头文件确认；重写用 system_wq/WORK_CPU_UNBOUND 与标准时间 API |
| U11 | ic_role 非 0/1 值：驱动按 non-1 处理 log_tag/组名但把原值传给框架；框架是否接受未知 | 代码确认；行为边界未验证 | 框架侧校验或重写时显式拒绝非法 role |
| U12 | 多实例/双泵：last_usb_present、cp_cboot_short、ovp_type/flag、reg_info_0/1 为模块级单例；系统实际实例数与串扰后果 | 静态符号确认；fdt 只看到 master 节点 | 重写改为 per-device；确认产品是否双 CP |
| U13 | remove/shutdown 不注销 debugfs/ops/log、不 free IRQ、不取消 work；框架是否自动回收；remove 后 UAF 风险 | 反汇编确认缺少调用；mca_sysfs/platform_class 清理行为未知 | 反汇编框架 unregister 逻辑；重写完整清理 |
| U14 | PM：suspend 关 ADC 并置 i2c_is_working=0，resume 空，complete 置 1；ADC 由谁恢复、complete 调用时机 | 代码确认；框架/硬件时序未验证 | 查平台 PM 流程；重写明确 resume 行为 |
| U15 | DT：client->dev.of_node 取 client+0x320；mca_parse_dts_u32 默认值语义；数组缺省保持 0；support_reverse_quick_charge 仅存在性判断 | 反汇编/调用点；偏移依赖内核 ABI | 重写用 of_property_read_u32/array + 显式默认 |
| U16 | SY 差异：FSW 4 位/掩码边界；USB/WPC 特殊值用 7500（非 SC v1/2 的 6500）；bus OVP 固定 v3 表（step 800）；bus OCP 固定 2100/150；无 PMID2/alarm/IBAT | 仅 SY 代码；无手册/实测 | 查 SY6541 手册；台架验证特殊阈值 |
| U17 | FSW 数值单位（600 的含义）与阈值写后无回读校验（确认无回读；硬件是否需校验/何时生效未知） | 代码无回读；日志/常量未标单位 | 查手册；重写加读回校验 |
| U18 | ADC 通道名（IBUS/VBUS/VUSB/VWPC/VOUT/VBAT/IBAT/TBAT/TDIE，来自 BTF 枚举名顺序）与各公式单位（mA/mV/℃） | 地址 0x17+2*ch 已确认；公式为整数常量 | 查手册/原厂驱动核对 LSB 与单位 |
| U19 | TDIE 口径不一致：SC get_tdie=0x28*5（仅 v3 有效）vs ADC ch8=raw>>1；SY get_tdie=0x24*495/1000（无 -40，读 0x23 高位未用）vs ADC ch8=raw*495/1000-40 | 代码确认；单位/正确性未知 | 实测温度并与热电偶比对；统一口径 |
| U20 | enable_ovpgate 读回失败时可能误判成功（保留初值）；重试循环的最终返回值 | 仅伪代码分析 | 重写直接按读回值判定并返回错误 |
| U21 | set_rcp 位操作/返回值细节（SC 0x40 bit7、SY 0x25 bit7；日志 "disable rcp: %d" 与 enable 参数关系） | 未逐行复核 | 读 0x5a9c/0x5b70；重写按 bit7=en 并加日志 |
| U22 | HWID 业务含义：platform_version==3 且 hwid_value==0x10004 的“EN BUCK 项目”条件；client->addr 改 0x6F 的影响 | 字段名/偏移已由 mca_hwid.ko 确认；业务含义未确认 | 查 mca_hwid.ko 及项目 HWID 定义；确认 0x6F 硬件 |
| U23 | log ops：SY dump_log_context 仅 5 列（ch2,ch1,ch0,ch5,ch4，缺 IBAT），head 为 6 列；框架如何对齐 | 代码确认；是否仅为日志错位未知 | 与 mca_log.ko 约定核对；建议补齐 IBAT 或同步改 head |
| U24 | debugfs：实际挂载父目录/完整路径由 mca_sysfs 决定；属性表项 32B 字段布局来自 .data/rela；remove 后是否删除组 | 组名/属性名确认；框架行为未反汇编 | 查 mca_sysfs.ko；确认用户态是否依赖路径 |
| U25 | 事件去重/清除：除 CBOOT 边沿外每次 dump 重复上报且不写清除；CBOOT 事件第三参数在反编译中省略（推断 0）；TSHUT 4B 数据指针的框架期望 | 代码确认无清除；未实测事件风暴 | 查 mca_event 消费方；重写加清除/限速与显式 NULL/数据长度 |
| U26 | dump 块读失败时缓冲清零仍进入异常判断，可能误报 VOUT UVLO/VIN/各故障 | 代码确认；实际 I2C 失败频率未知 | 重写：读失败直接返回，不进入异常判断 |
| U27 | OTP/看门狗：驱动无 OTP 阈值配置（仅读 0x13 bit6 TSHUT 状态）；0x0D 看门狗/超时仅 init 写 0x28、可被 ops_cp_set_adjustadble_timeout 改写，无超时处理/复位逻辑 | 全模块代码未见 OTP/看门狗超时处理 | 确认产品是否需要 OTP/看门狗；需要则补配置与超时恢复 |
| U28 | SY6541/双泵 DT：解包 fdt 只找到 sc8585_master@6e（无 slave 节点、无 ic_role）；实际项目是否双泵、slave 节点定义、SY 对应哪个节点 | fdt 与 HAL_CROSSCHECK.md（未找到独立 dtbo） | 向平台 DT 仓库/HAL 确认；补 slave 节点与 ic_role |
| U29 | chg_mode 只在 0..2，正常不可达 BUG_ON(chg_mode>2)；mode 3/7（RESERVED）映射到 chg_mode 2、work_mode 2/6 且不报错；外部脏值触发 BUG 的可能性 | 模式表/代码常量确认；外部能否污染 +0xfc 未验证 | 重写改为显式校验并拒绝非法 mode/chg_mode |

（HAL/用户态待核对项 H1–H10 见第 13 节，不计入 U 编号。）

## 12. 函数覆盖率（108 / 108）

核对方法：ELF .symtab 中 STT_FUNC 共 108 个（SC/SY 同名各计一个），逐个在本文出现。
- 第 8.2 节 ops 表覆盖全部 66 个 ops 包装函数（SC 35 + SY 31，函数名与地址均列出）。
- 本节列出其余 42 个，分四组。

### 12.1 入口/框架/调试（6）
init_module@0x4（.init.text）、cleanup_module@0x4（.exit.text）、
cp_debugfs_show@0x4（SC）、cp_debugfs_store@0x45c（SC）、
cp_debugfs_show@0x230（SY）、cp_debugfs_store@0x5a0（SY）。

### 12.2 生命周期/中断/PM/日志（19）
sc8581_probe@0x6e4、sc8581_remove@0xfcc、sc8581_shutdown@0x10a0、
sc8581_init_device@0x127c、sc8581_suspend@0x6874、sc8581_resume@0x6980、
sc8581_i2c_complete@0x6824、sc8581_int_isr@0x2cd8、sc8581_irq_handler@0x11ac、
is_sy6541_cp@0x6a34、sy6541_probe@0x6c60、sy6541_init_device@0x6e8c、
sy6541_int_isr@0x75f4、sy6541_irq_handler@0x7520、sy_cp_enable_adc@0x698c、
sc8581_dump_log_head@0x669c、sc8581_dump_log_context@0x66e8、
sy6541_dump_log_head@0x8d8c、sy6541_dump_log_context@0x8dd8。

### 12.3 异常/ADC（4）
sc8581_dump_important_regs@0x1d80、sy6541_dump_important_regs@0x82a4、
cp_get_adc_data@0x2808（SC）、cp_get_adc_data@0x2a84（SY）。

### 12.4 底层配置/模式（13）
sc8581_set_operation_mode@0x2d48、sy6541_set_operation_mode@0x7664、
sc8581_set_fsw@0x3968、sy6541_set_fsw@0x7f28、
sc8581_enable_busucp@0x3a90、sy6541_enable_busucp@0x80f4、
sc8581_set_pmid2outuvp_th@0x3c40、sc8581_set_key@0x3d98、
sc8581_enable_ovpgate@0x25f0、sy6541_enable_ovpgate@0x8a2c、
sc8581_enable_charge@0x64f8、sy6541_enable_charge@0x8c44、sc8581_enable_qb@0x65c8。

合计 6 + 19 + 4 + 13 + 66 = 108。数据符号（sc8581_driver、sc8581_pm_ops、两套 chg_ops、
两套 debugfs 表、两套 log ops、of_match 表、MODULE_ALIAS 等）见第 2/8/9 节。

## 13. 与 HAL / 用户态交叉核对

### 13.1 可核对的本地证据

- re_drivers/HAL_CROSSCHECK.md（ROM 解包交叉核对文档，根目录 rom/unpacked）：
  - vendor/bin 为空，vendor.xiaomi.hardware.micharge-service（rc 指向）不存在 → micharge HAL
    二进制无法检查，mca 充电用户态与内核/sysfs 的交互实现无法验证（该文档 UNVERIFIED #7）。
  - modules.load 第 158 行加载 sc8581_sy6541.ko、第 159 行 bq27z561.ko；
    vendor_dlkm/lib/modules 中 mca_*.ko 共 48 个。
  - 未找到 SC8581/SY6541 固件，也未找到独立的 mca dtbo/参数文本文件；
    BAA/thermal 充电配置为不可读编码（#6）。fdt 中仅见 sc8585_master@6e 节点。
  - 充电侧 ROM 存在完整 mca 内核模块、sc8581_sy6541.ko 与 micharge rc/sysfs 权限配置（#5）。
- 本模块 modinfo depends：mca_log、mca_event、mca_charge_mievent、mca_sysfs、
  mca_platform_cp_class、mca_hwid、mca_parse_dts（7 个）。重写/替换时需保持加载顺序
  或改掉这些依赖；modules.load 中这些模块必须先于第 158 行加载（本次未逐个核对行号）。
- 用户态可直接见到的本模块产物：debugfs 组 sc85xx_00/01、sy6541_00/01（属性
  address/count/data）；无 sysfs/proc 节点。在 re_drivers 内检索这些节点名，仅命中
  本驱动的反汇编/元数据/SPEC 本身，未找到本地（含 HAL_CROSSCHECK 所述 ROM 材料）的
  调用方引用——注意 ROM 的 vendor/bin 缺失，这不是全量“无使用方”证明。
- 内核侧对外契约：platform_class_cp_ops 50 槽、log id 5、mca 事件 0x15..0x25、
  MI 0x3b、DT 属性（见 2.5/8/9 节）。

### 13.2 与 HAL/用户态的待核对契约（H1–H10）

| 编号 | 待核对问题 | 本 SPEC 依据 | 不符的后果 |
|---|---|---|---|
| H1 | HAL 实际调用哪些 ops 槽；set_mode 的 mode 数值语义；enable_ovpgate_with_check 的 type 位号；get_int_stat 的 index 与返回值；get_errorhl_stat 的 1/2；get_battery_present 极性；get_tdie 单位；set_adjustadble_timeout 期望（SC 全字节写 vs SY 低 6 位）；get_bypass_support=1 是否必须；get_charge_enable 对 SY 读 0x0A bit1 是否接受 | 6.4、8.2、U05/U06/U19 | 语义不匹配，HAL 误判充电状态/拒绝工作 |
| H2 | 事件 0x15..0x25 与 MI 0x3b 的消费方、名称与数据格式（TSHUT 4B；CBOOT 第三参数推断为 0；USB 事件 0x15/0x16） | 第 7 节、U02 | 事件不被识别/类型错位 |
| H3 | 充电日志 log id 5 的列定义与数量；SY context 仅 5 列（缺 IBAT）是否影响解析 | 8.3、U23 | 日志错列/少一列 |
| H4 | debugfs 完整路径、组名 sc85xx_00/01、sy6541_00/01 与属性 address/count/data 是否被工厂/诊断工具使用；是否必需 data 写寄存器 | 第 9 节、U24 | 只读化/移除会破坏产线工具；保留则安全风险 |
| H5 | 是否双实例（master+slave）及 slave DT 节点/ic_role；驱动加载与 mca_* 的顺序 | 2.2/2.5、U28、13.1 | 双泵只监控一片/probe 依赖失败 |
| H6 | 各阈值属性单位（mV/mA）与 fsw 单位；哪些项目使用哪些属性；是否有非 DT 参数文件 | 2.5、4.7、U17 | 阈值/频率编码错位 |
| H7 | SY6541 项目：DT 节点（sc8585_master 在运行时被识别为 0x46）与 SY 路径差异是否被接受 | 2.3、6.3、U16 | SY 阈值/模式错误 |
| H8 | PM/wakeup：suspend 关 ADC、resume 空、complete 置 i2c_is_working=1；谁负责恢复 ADC；wakeup 能力与 500ms 唤醒超时预期 | 2.6、U14 | 挂起后 ADC 不恢复或功耗异常 |
| H9 | DFX 是否依赖日志中的函数名/源行号/固定字符串（如 "sucess read device id"、行号常量 0x4c 等） | 第 10 节 | 重写改日志会破坏解析 |
| H10 | debugfs 权限（0664/0600）与 SELinux 策略；data 写是否只允许 root/工厂 | 9.1 | 权限不足或过宽 |

### 13.3 结论

1. 现有材料无法证明 HAL 实际使用了哪些 ops 槽/事件/debugfs 节点（micharge-service 缺失）。
   本 SPEC 已把对外契约（名称、槽位、事件号、日志列、节点名）全部列出，并把推断项集中标注；
   重写前应由 HAL 侧按 H1–H10 逐条确认，尤其是保持名称/槽位/事件值不变。
2. 驱动侧可确认需保持的外部标识：i2c_driver.name=sc8581_charger_pump；compatible 串
   sc8581/sc8585_master/sc8585_slave；ops 表 50 槽；log id 5 与 head/context 列；debugfs
   组名与 address/count/data 属性；DT 属性名（2.5）；MI 事件 0x3b 与 CP 事件 0x15..0x25。
3. HAL 侧若不再使用 MCA 框架，可整体替换注册/事件/日志接口，但必须保留 6/7 节的硬件行为
   与 2.5 节的 DT 语义；若保留 MCA，则必须按 U02/U03 反汇编结果核对接口签名与枚举。

## 14. 安全缺口清单与重写建议

### 14.1 已确认的安全/可靠性缺口（按严重度）

1. **debugfs data 可写任意 I2C 寄存器**（9.3）：store id=2 无寄存器范围、无白名单、
   无功能限制；data 权限 0600 仅挡住非 root，root/工厂工具可任意改芯片配置。
2. **debugfs show id=2 输出拼接无容量检查**（9.2）：strnlen(buf, SIZE_MAX) + memcpy
   追加，仅 tmp 600B 有 fortify 检查；输出总长可超过框架缓冲（count 上限 66 时约 400B，
   但若全局 reg_info_1 被并发修改可更大）。write 无锁、与 work 并发。
3. **模块级全局状态 + 无锁**（7.1/9.1、U12）：last_usb_present、cp_cboot_short、ovp_type、
   ovp_enable_flag、reg_info_0/1 跨实例共享；并发 debugfs/show/work/remove 可产生数据竞争。
   多 CP 实例会互相触发/抑制 USB、CBOOT、OVPGATE 事件与开关。
4. **生命周期不完整**（U13）：remove 不注销 debugfs/ops/log、不 cancel work、不 free_irq、
   不释放 GPIO；probe 失败路径已有 IRQ/work 但无清理；debugfs 可能访问已释放 dev（UAF）。
5. **读失败后按默认值继续**（U20/U26）：SC/SY init 与 set_operation_mode 在 I2C 读失败时按
   0/默认值写回；dump 读失败使缓冲清零仍进入异常判断，可能误报 VOUT UVLO/VIN/故障事件；
   ADC 失败不写 *out（调用方可能读到未初始化/旧值）。
6. **事件不清除、不去重、不限速**（U25）：每次中断/工作队列 dump 都重复上报同一故障
   （除 CBOOT 边沿）；无清除动作；中断风暴会放大事件与寄存器打印。
7. **阈值写后无回读校验、错误不返回**（U17）：芯片配置失败仅留日志；SC init 的错误累积只
   覆盖 0x6C/0x6D 与 set_operation_mode 返回值，I2C 完全不通也可能“成功”返回 0。
8. **日志放大**：每次 dump 打印 0x00–0x1F（SY 无 0x00? 有）与 0x6E 区域，中断频繁时刷屏。
9. **slave 的 nlpm GPIO**：probe 不为 slave 申请/输出，但 shutdown 对 slave 仍调用
   gpio_to_desc(nlpm_gpio)→输出低；master probe 的 msleep(400) 可延长启动且失败无回退。
10. **HWID 改 I2C 地址**（2.2）：命中 EN BUCK 项目（platform_version==3 && hwid_value==0x10004）
    后 client->addr=0x6F；若硬件不匹配则后续 I2C 全失败且无回退重试。
11. **SY 细节**：enable_charge 在 0xF6!=0x20 时调用完整 sy6541_init_device（副作用大）且不写
    电荷位；SY get_tdie 只使用低字节 0x24；log context 缺 IBAT 一列（U19/U23）。
12. **OTP/看门狗**：无 OTP 阈值配置与看门狗超时处理逻辑（U27）；仅依赖硬件 TSHUT/超时状态。
13. **OVPGATE 位图**：enable_ovpgate_with_check 的静态 32 位位图与 flag 在多实例/多源场景下
    会错误地开关总 OVPGATE；与 U12 叠加。

### 14.2 重写必复刻清单

- SC/SY 两套 `init_device` 序列与读默认值（6.2/6.3）、模式表与 set_operation_mode 顺序、
  全部阈值公式/位域/掩码（第 4 节）、FSW 范围与步进、set_key 序列与 0x84=3（仅 v3+reverse）、
  SC 的 alarm/PMID2、SY 的 0xF3/0xF6 行为。
- 芯片识别：先 is_sy6541_cp（0x46），再 SC ID（0x61/0x85/0x81）；HWID 地址调整；失败时
  MI 0x3b 与 0x23 事件（若 HAL/DFX 仍需）。
- 中断/PM：cp-int 下降沿 + ONESHOT + irq_wake、pm_wakeup_dev_event、工作队列 dump 判定顺序
  与事件号、ovpgate 校验、revchg/charge/ovpgate 读回循环、SY enable_charge 的 0xF6 守卫。
- DT 属性名与默认值、数组语义；nlpm GPIO 仅 master 申请+输出高+msleep(400)、shutdown 输出低；
  remove/suspend 关 ADC；complete/resume 行为（或按 H8 核对后的约定）。
- 对外名称/注册：driver.name、compatible 串、ops 50 槽顺序与函数语义、log id 5 与 head/context
  列定义、debugfs 组名/属性名/权限（按 H4 确认）、wakeup 能力。

### 14.3 必修改 / 可替换 / 测试建议

- 必修改：i2c 访问加 mutex；所有静态状态入 per-device 结构；读写失败即返回错误（不按默认值
  继续）；阈值/FSW 写后读回校验；事件清除/去重/限速（读清或加 mask）；dump 读失败直接返回；
  debugfs 默认只读 + 地址/数值白名单 + count/输出上限；remove 完整注销（cancel_delayed_work_sync、
  free_irq、注销 ops/log/debugfs、释放 GPIO）与 probe 失败回滚；标准 INIT_DELAYED_WORK /
  queue_delayed_work / system_wq；IC role 校验；DT 数值范围与单位校验；HWID 改地址失败回退；
  SY 日志列补齐；统一 TDIE/ADC 口径；明确 PM resume 是否重开 ADC。
- 可替换/删除（若无对应框架/需求）：mca 日志宏改为 dev_err/dev_info；mca_event/MI/ops/log 注册
  改为目标框架对应接口（保持语义）；mca_debugfs 改为自建 debugfs；未使用结构字段；冗余日志；
  保留 SY 未实现槽为 NULL；可删除 600B 拼接缓冲（改为有界 scnprintf）。
- 建议新增（按需求）：模块参数 gating debugfs 写（默认关）；可配置的事件 mask/诊断开关；
  OTP 阈值与看门狗超时恢复（若产品要求）；必要 sysfs/uevent（若 HAL 需要）。
- 测试建议：阈值编码表驱动单测（含 clamp、USB/WPC 特殊值、负值回绕、边界模式）；I2C 读/写失败
  注入；SC/SY 两路径 probe/init/模式/ADC 原型测试；多实例与并发（debugfs/work/remove）；PM
  cycle；事件触发与去重/清除；DT 属性缺省/非法值；HWID 命中/未命中；slave 无 nlpm GPIO 场景。

## 附录 A. 文档版本

- v0.1（本稿）：依据上一轮核实的 108 函数分析落盘，补充 debugfs、ops 槽位、UNVERIFIED U01–U29、
  函数覆盖率 108/108、HAL/用户态待核对 H1–H10、安全缺口与重写建议。
- 后续可补充（不影响现有结论）：反汇编 mca_event/mca_log/mca_sysfs/mca_platform_cp_class/
  mca_charge_mievent 的接口签名与 debugfs 路径；复核 SY enable_charge/set_rcp 等小函数细节；
  与 HAL 侧逐条确认 H1–H10 后更新 U02/U03/U16 等条目。
