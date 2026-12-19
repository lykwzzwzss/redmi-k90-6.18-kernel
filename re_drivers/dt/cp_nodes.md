# CP / 充电（SC8581、BQ27Z561、mca）设备树节点分析

本文分析充电泵（CP）、电量计（FG）和 mca 充电框架相关的设备树节点。数据来源与 MiTEE 文档相同：`/home/kokomi/projects/k90kernel/k90_annibale_dump/info/fdt.dts`（43807 行，SHA-256 `4cf42250c8292eae5eb29f7de0d525b74851a75195447883891f14c0127dbf3e`）；行号均指该文件。`dtc -I dtb -O dts` 往返复核了 `i2c@a94000`（24924 行）等节点，生成文件为 `re_drivers/dt/raw/fdt_from_dtb.dts`；原始摘录为 `re_drivers/dt/raw/cp_nodes_raw.txt`。

驱动反编译与元数据：`re_drivers/mipps/decompiled/sc8581_sy6541.decomp.c`、`re_drivers/mipps/meta/sc8581_sy6541.*`。内核引用：`include/dt-bindings/clock/qcom,gcc-sun.h`、`drivers/i2c/busses/i2c-qcom-geni.c`、`include/linux/gunyah/gh_msgq.h` 等（均相对 `/home/kokomi/projects/k90kernel/kernel`）。

## 1. I2C 控制器

### 1.1 父节点 `/soc/qcom,qupv3_1_geni_se@ac0000`（24559-24573，phandle `0x271`）

```dts
		qcom,qupv3_1_geni_se@ac0000 {
			compatible = "qcom,geni-se-qup";
			reg = <0xac0000 0x2000>;
			#address-cells = <0x01>;
			#size-cells = <0x01>;
			clock-names = "m-ahb", "s-ahb";
			clocks = <0x35 0x7d 0x35 0x7e>;
			iommus = <0x7c 0xa3 0x00>;
			memory-region = <0x272>;
			qcom,iommu-geometry = <0x40000000 0x10000000>;
			qcom,iommu-dma = "fastmap";
			dma-coherent;
			ranges;
			status = "ok";
			phandle = <0x271>;
```

说明：`reg` 为 QUPv3 wrapper1 的 GENI SE 寄存器窗口；`clock-names` 的 `m-ahb/s-ahb` 对应 `clocks` 的两个 gcc clock id（0x7d=125、0x7e=126）；phandle `0x35` 解析为 `/soc/clock-controller@100000`（`qcom,sun-gcc`）。`memory-region=<0x272>`、`iommus=<0x7c ...>` 未在本文展开。

### 1.2 `/soc/qcom,qupv3_1_geni_se@ac0000/i2c@a94000`（24924-24941，phandle `0x51c`）

```dts
			i2c@a94000 {
				compatible = "qcom,i2c-geni";
				reg = <0xa94000 0x4000>;
				#address-cells = <0x01>;
				#size-cells = <0x00>;
				interrupts = <0x00 0x166 0x04>;
				clock-names = "se-clk";
				clocks = <0x35 0x62>;
				interconnect-names = "qup-core", "qup-config", "qup-memory";
				interconnects = <0x273 0x27 0x273 0x237 0x7f 0x02 0x80 0x217 0x7e 0x06 0x49 0x201>;
				pinctrl-names = "default", "sleep";
				pinctrl-0 = <0x2ac 0x2ad>;
				pinctrl-1 = <0x2ae>;
				dmas = <0x26f 0x00 0x05 0x03 0x40 0x00 0x26f 0x01 0x05 0x03 0x40 0x00>;
				dma-names = "tx", "rx";
				qcom,shared;
				status = "ok";
				phandle = <0x51c>;
```

| 属性 | 解析 |
| --- | --- |
| `compatible` | `qcom,i2c-geni`，由 `drivers/i2c/busses/i2c-qcom-geni.c` 的 GENI I2C 驱动匹配。 |
| `reg` | `0xa94000`，长度 `0x4000`。 |
| `interrupts` | 节点本身无 `interrupt-parent`，继承父级：`/soc` 在 763 行设置 `interrupt-parent = <0x01>`；phandle `0x01` 为 `/soc/interrupt-controller@16000000`（`arm,gic-v3`，`#interrupt-cells=3`）。因此 `<0 0x166 4>` 表示 GIC 类型 0（SPI）、编号 `0x166=358`、触发类型 `4=IRQ_TYPE_LEVEL_HIGH`。 |
| `clock-names`/`clocks` | `se-clk` 对应 gcc phandle `0x35` 和 clock id `0x62=98`；`qcom,gcc-sun.h:108` 定义为 `GCC_QUPV3_WRAP1_S5_CLK 98`，即 QUPv3 wrapper1 SE5 时钟。 |
| `pinctrl-0` | `<0x2ac 0x2ad>` → `qupv3_se5_i2c_sda_active`、`qupv3_se5_i2c_scl_active`（GPIO52/53，function `qup1_se5_l0/l1`，drive-strength 2，bias-pull-up，`qcom,i2c_pull`）。 |
| `pinctrl-1` | `<0x2ae>` → `qupv3_se5_i2c_sleep`（GPIO52/53 切回 gpio function，drive-strength 2）。 |
| `dmas` / `dma-names` | gpi-dma phandle `0x26f`（`/soc/qcom,gpi-dma@a00000`）；tx/rx 各一。 |
| `qcom,shared`、`status=ok`、`phandle=0x51c` | 节点启用，phandle 未在本文其它地方使用。 |
| I2C 速率 | 节点未出现 `clock-frequency` 属性；速率由驱动默认值/运行时决定，DT 未给出。 |

引脚配置节点内容（取自 pinctrl 组 `/soc/pinctrl@f000000/qupv3_se5_i2c_pins` 的 0x2ac/0x2ad/0x2ae 节点，压缩排版；gpio52/53 对应 tlmm phandle 0x27）：

```dts
				qupv3_se5_i2c_sda_active {
					phandle = <0x2ac>;
					mux { pins = "gpio52"; function = "qup1_se5_l0"; };
					config { pins = "gpio52"; drive-strength = <0x02>; bias-pull-up; qcom,i2c_pull; };
				};
				qupv3_se5_i2c_scl_active {
					phandle = <0x2ad>;
					mux { pins = "gpio53"; function = "qup1_se5_l1"; };
					config { pins = "gpio53"; drive-strength = <0x02>; bias-pull-up; qcom,i2c_pull; };
				};
				qupv3_se5_i2c_sleep {
					phandle = <0x2ae>;
					mux { pins = "gpio52", "gpio53"; function = "gpio"; };
					config { pins = "gpio52", "gpio53"; drive-strength = <0x02>; };
				};
```

### 1.3 Linux i2c 总线编号

- `/aliases`（36-50 行）没有 `i2cN` 别名；只有 `serial0`、`hsuart0`、`spi0`、`swr0`-`swr4`、`ufshc1`、`mmc1` 等。
- `__symbols__`（43699 行）给出 `qupv3_se5_i2c = "/soc/qcom,qupv3_1_geni_se@ac0000/i2c@a94000"`。这是设备树 label/symbol，不是 Linux 的 i2c adapter 编号。
- 内核 `drivers/i2c/busses/i2c-qcom-geni.c:925` 调用 `i2c_add_adapter(&gi2c->adap)` 动态分配 adapter；全文件 `grep -n of_alias_get_id` 无命中。因此 Linux 的 `i2c-N` 不能由 DT 静态推出，硬件确定为 QUPv3_1 SE5。dmesg 中未检索到 i2c adapter 注册行（仅有其它 i2c 打印）。 /* UNVERIFIED: Linux i2c 总线号 i2c-N 无法从 DT/dmesg 确认，需运行态 /sys/class/i2c-adapter 或启动日志 */

## 2. SC8581 充电泵（`sc8585_master@6e`）

### 2.1 DTS 原文（24961-24980）

```dts
				sc8585_master@6e {
					compatible = "sc8585_master";
					status = "ok";
					ic_role = <0x00>;
					reg = <0x6e>;
					pinctrl-names = "default";
					pinctrl-0 = <0x696 0x697>;
					cp-int = <0x27 0x44 0x00>;
					cp-nlpm-gpio = <0x27 0x6e 0x00>;
					bat-ovp-threshold = <0x128e>;
					bat-ovp-alarm-threshold = <0x122a>;
					bus-ovp-threshold = <0x5208 0x2af8 0x1770>;
					usb-ovp-threshold = <0x5208 0x36b0 0x1964>;
					bus-ocp-threshold = <0x13ec 0x16da 0x1388>;
					wpc-ovp-threshold = <0x5208>;
					out-ovp-threshold = <0x1388>;
					pmid2-uvp-threshold = <0x64>;
					pmid2-ovp-threshold = <0x258>;
					support_reverse_quick_charge;
				};
```

### 2.2 引脚、GPIO 与中断

`pinctrl-0 = <0x696 0x697>`，顺序为 NLPM（0x696）在前、INT（0x697）在后：

```dts
			charger_cp_nlpm_default {
				phandle = <0x696>;
				mux { pins = "gpio110"; function = "gpio"; };
				config { pins = "gpio110"; drive-strength = <0x02>; bias-disable; };
			};
			charger_cp_int_default {
				phandle = <0x697>;
				mux { pins = "gpio68"; function = "gpio"; };
				config { pins = "gpio68"; drive-strength = <0x02>; bias-pull-up; input-enable; qcom,apps; };
			};
```

- `0x27` 为 `/soc/pinctrl@f000000`（`qcom,sun-tlmm`，`#gpio-cells=2`，`gpio-controller`）的 phandle（1242 行起）。因此 `cp-int = <0x27 0x44 0x00>` 为 TLMM GPIO `0x44=68`，flags `0`；`cp-nlpm-gpio = <0x27 0x6e 0x00>` 为 TLMM GPIO `0x6e=110`，flags `0`。
- `qcom,gpios-reserved = <0x24 0x25 0x26 0x27 0x4a 0x30 0x31 0x32 0x33>`（tlmm 1251 行，即 36/37/38/39/74/48/49/50/51）不包含 GPIO 68 与 110。
- 驱动解析（`sc8581_sy6541.decomp.c`）：`ic_role` 读入 `plVar3+0x114`（387 行，DT 为 0）；`cp-int` 用 `of_get_named_gpio(...,"cp-int",0)` 读入 `plVar3+0x34`（394-401 行），`cp-nlpm-gpio` 读入 `plVar3+0x35`（403-408 行）。
- 因为 `ic_role==0`，解析阶段会 `devm_gpio_request(cp-nlpm-gpio)`、`gpiod_direction_output_raw(desc,1)` 并 `msleep(400)`（428-447 行）。在检测到有效 CP device id 后，驱动对 `cp-int` 执行 `devm_gpio_request`、`gpiod_to_irq`、`request_threaded_irq(..., flags=0x2002, ...)`，并 `irq_set_irq_wake(...,1)`（536-556 行）。即 `cp-int` 是中断输入，`cp-nlpm-gpio` 是输出控制（代码初始驱动为高）。
- 引脚配置：INT 引脚为 gpio、上拉、输入使能、`qcom,apps`；NLPM 引脚为 gpio、bias-disable。与驱动用法相符。

### 2.3 阈值属性与驱动解析

| 属性 | DT 值 | 十进制 | 驱动解析行 | 驱动默认值（未给属性时） |
| --- | --- | --- | --- | --- |
| `ic_role` | `0` | 0 | 387 | 0 |
| `bat-ovp-threshold` | `0x128e` | 4750 | 410 | 4500 (`0x1194`) |
| `bat-ovp-alarm-threshold` | `0x122a` | 4650 | 411 | 4400 (`0x1130`) |
| `bus-ovp-threshold` | `<0x5208 0x2af8 0x1770>` | `<21000 11000 6000>` | 412 | 无默认（数组 3 项） |
| `usb-ovp-threshold` | `<0x5208 0x36b0 0x1964>` | `<21000 14000 6500>` | 415 | 无默认（数组 3 项） |
| `bus-ocp-threshold` | `<0x13ec 0x16da 0x1388>` | `<5100 5850 5000>` | 419 | 无默认（数组 3 项） |
| `wpc-ovp-threshold` | `0x5208` | 21000 | 422 | 22000 |
| `out-ovp-threshold` | `0x1388` | 5000 | 423 | 5000 |
| `pmid2-uvp-threshold` | `0x64` | 100 | 424 | 100 |
| `pmid2-ovp-threshold` | `0x258` | 600 | 425 | 600 |
| `support_reverse_quick_charge` | 存在 | - | 426-427 | 写入 `plVar3+0x1ae` 的布尔值 |

驱动说明这些数值没有在 DT 或代码中标注物理单位；从属性名和数量级看是 mV/mA 级别，但静态材料未给出单位定义。 /* UNVERIFIED: sc8581 阈值属性（bat/bus/usb/out/wpc/pmid2 的 OVP/UVP/OCP）的物理单位未在 DT 或驱动代码中明文给出 */

### 2.4 sc8581 驱动、芯片类型识别与寄存器换算

模块元数据（`sc8581_sy6541.modinfo.txt`）：`description=southchip SC8581 driver`、`name=sc8581_sy6541`、`depends=mca_log,mca_event,mca_charge_mievent,mca_sysfs,mca_platform_cp_class,mca_hwid,mca_parse_dts`；OF modalias 别名包括 `of:N*T*Csc8581`、`of:N*T*Csc8581C*`、`of:N*T*Csc8585_master`、`of:N*T*Csc8585_masterC*`、`of:N*T*Csc8585_slave`、`of:N*T*Csc8585_slaveC*`。DT compatible 正好是 `sc8585_master`，与别名匹配。 /* UNVERIFIED: /soc/.../sc8585_master@6e 到 sc8581_sy6541.ko 的实际运行态绑定未从 sysfs/日志确认，且该机实际芯片 device id 未知 */

芯片类型识别（`sc8581_probe`，decomp 449-525）：`is_sy6541_cp()` 返回 `0x46` 时置类型 `5` 并走 `sy6541_probe`；否则从 I2C 寄存器 `0x6e` 读 device id：`0x61`→类型 1、`0x81`→类型 2、`0x85`→类型 3，其它值报错退出；类型存入 `plVar3+0x104`。代码中大量分支直接判断 `*(int*)(plVar3+0x104) == 3`，即类型 3（device id `0x85`）；类型 1/2 与 3/5 的寄存器换算存在差异。dt 未给出 device id。 /* UNVERIFIED: 本机实际 device id/芯片类型（0x61、0x81、0x85 或 SY6541）无法从静态 DT 确定，因此下文涉及类型分支的最终写入值需以运行态为准 */

以下为 `sc8581_set_operation_mode`（decomp 1600-2022）及 `sc8581_set_pmid2outuvp_th`（decomp 2154-2198）中的寄存器换算。所有 `& 0x1f`、`& 0xf`、`& 0x7`、`& 3` 均为 C 位运算，先取商再掩码。

| 阈值 | 写入寄存器/位域 | 反编译代码公式 | 代入 DT 后的编码 | 证据行 |
| --- | --- | --- | --- | --- |
| `bat-ovp-threshold` | reg 1, bits [4:0] | `(max(v, 0x1162=4450) - 4450) / 0x19(25) & 0x1f` | 4750 → 12 (`0xc`) | 1753-1767 |
| `bat-ovp-alarm-threshold` | reg 0x6c, bits [4:0] | 同上（下限 4450、步长 25） | 4650 → 8 (`0x8`) | 1789-1803 |
| `usb-ovp-threshold` | reg 3, bits [3:0] | 类型 3：`v==0x1d4c(7500)` → 15，否则 `(v-11000)/1000`；其它类型：`v==0x1964(6500)` → 15，否则同式 | DT 三值：类型 3 下为 10、3、`(6500-11000)/1000 = -4 → &0xf = 12 (0xc)`；非类型 3 下为 10、3、15。实际取决于运行态类型 | 1875-1900 |
| `bus-ovp-threshold` | reg 5, bits [4:2]（掩码由 `0x3cfcfc` 按运行态索引移位得到） | 运行态索引 `*(u32*)(param+0xfc)`（0..2）选 min/max；`(clamped_threshold - base)/step`，再 `<<2` 写入；base/step 由芯片类型及运行时索引查表 | 代码中类型 3 的档位边界基数为 15000/7500/3750，非类型 3 为 14000/7000/3500；对应上界为 22000/13300/5500。步进表位于 `DAT_00103188` 等地址，本次未逐项展开，DT 三值（21000/11000/6000）与运行时索引的对应关系未确认，因而不给出最终编码 | 1808-1874 |
| `bus-ocp-threshold` | reg 6, bits [4:0] | 类型 3：`max(v, 0x834=2100)` 后 `(v-2100)/0x96(150)`；其它：`max(v, 0x9c4=2500)` 后 `(v-2500)/0x7d(125)`，再 `& 0x1f` | 取数组三值 5100/5850/5000：类型 3 → 20、25、19；非类型 3 → 20、26、20（假定数组元素按该顺序取用；运行时索引 `lVar15` 与元素的对应关系未确认） | 1901-1924 |
| `wpc-ovp-threshold` | reg 4, bits [3:0] | 类型 3：`v==0x1d4c(7500)` → 15，否则 `(v-11000)/1000`；其它：`v==0x1964(6500)` → 15，否则同式 | DT 21000 → 10（两种类型均同） | 1929-1950 |
| `out-ovp-threshold` | reg 5, bits [1:0] | `(max(v, 0x12c0=4800) - 4800) / 200 & 3` | 5000 → 1 | 1955-1969 |
| `pmid2-uvp-threshold` | reg 9, bits [2:0] | 类型 3：`v < 8` → 0，否则 5；其它：`max(v, 100)` 后 `(v-100)/0x32(50) & 7`；若类型 3 且 `support_reverse_quick_charge` 置位，则另外通过 `sc8581_set_key` 写 reg 0x84=3 | DT 100 → 0（非类型 3）；类型 3 下 100 → 5 | 2140-2198 |
| `pmid2-ovp-threshold` | reg 8, bits [2:0] | `(max(v, 200) - 200) / 100 & 7` | 600 → 4 | 1975-1989 |

补充：`sc8581_set_operation_mode` 会按运行态对多个寄存器做“读-改-写”，因此上表的最终位域值必须与运行时其它代码路径（例如模式切换、写保护 key）结合看；上表只反映本函数中的直接换算公式。`usb-ovp`、`bus-ocp`、`wpc-ovp` 的三元素数组均是按运行时索引 `lVar15` 取其中一个元素写入（不是三个同时写入）；上表将三个 DT 元素分别代入，只用于展示各元素在对应分支下的结果，元素与运行模式的对应关系未验证。

`bus-ovp` 的换算依赖运行时 work mode 索引和多张常量表，且类型 1/2/3 与类型 5 的走法不同（1842-1874 行的 `type-1 < 3` 分支才写 reg 5；类型 5 在本路径不写）。DT 的 3 个 bus-ovp 值分别对应哪个模式索引、每档的 step 常量表，未能在本轮静态分析中完全确认。 /* UNVERIFIED: bus-ovp-threshold 三个 DT 元素到运行时 mode 索引的映射，以及各类型下的完整 base/step 表，未能从当前反编译输出全部确认 */

## 3. BQ27Z561 电量计（`bq27z561_standlone@55`）

### 3.1 DTS 原文（24943-24959）

```dts
				bq27z561_standlone@55 {
					compatible = "ti,bq27z561_master";
					ic_role = <0x00>;
					reg = <0x55>;
					unseal_key = <0xa635cf41>;
					bq,charge-full-design = <0x1b80>;
					soh_th = <0x5c>;
					cycle_th = <0x190>;
					cycle_step = <0x32>;
					resistance-id = <0x186a0>;
					support_new_soc_smooth;
					status = "ok";
					base_termv = <0xbb8>;
					base_termv_gl = <0xbea>;
					delta_soh_compesation = <0x00 0x00 0x32 0x01 0x64 0x03 0x96 0x04 0xc8 0x06 0xfa 0x08 0x12c 0x0a 0x15e 0x0c 0x190 0x0e 0x1c2 0x0e 0x1f4 0x0e>;
					delta_soh_compesation_gl = <0x00 0x00 0x32 0x01 0x64 0x03 0x96 0x04 0xc8 0x05 0xfa 0x07 0x12c 0x09 0x15e 0x0b 0x190 0x0b 0x1c2 0x0b 0x1f4 0x0b>;
				};
```

| 属性 | 十六进制 | 十进制 |
| --- | --- | --- |
| `bq,charge-full-design` | `0x1b80` | 7040 |
| `soh_th` | `0x5c` | 92 |
| `cycle_th` | `0x190` | 400 |
| `cycle_step` | `0x32` | 50 |
| `resistance-id` | `0x186a0` | 100000 |
| `base_termv` | `0xbb8` | 3000 |
| `base_termv_gl` | `0xbea` | 3050 |
| `ic_role` | `0x00` | 0 |

- 节点名为 `bq27z561_standlone@55`（原文拼写如此），compatible `ti,bq27z561_master`。
- 模块文件 `vendor_dlkm/lib/modules/bq27z561.ko` 存在，`modules.load` 第 159 行加载；`modules.dep` 显示它依赖 mca_platform_fg_ic_ops、mca_hwid、mca_qcom_smem、mca_strategy_class、mca_parse_dts、mca_log、mca_event、mca_sysfs。
- `delta_soh_compesation`/`_gl` 为成对数值（0x00→0x00、0x32→0x01/0x03 等），按名字看是 SOH 补偿表；本文未反编译 bq27z561.ko，字段语义/单位未验证。 /* UNVERIFIED: bq27z561 属性（charge-full-design、soh_th、cycle_th、resistance-id、delta_soh_compesation 等）的语义与物理单位未由驱动反编译确认 */

## 4. mca 充电框架节点

### 4.1 全部 `/soc` 下 mca 相关节点清单

以下节点均直接位于 `/soc`。`status` 列为 DT 中显式值或 `(无)`；`无` 表示未写 status（按 Linux 约定默认启用）。

| 节点 | 行号 | compatible | status |
| --- | --- | --- | --- |
| `mca_parallel_cyclecount_para` | 33629-33631 | (无) | (无) |
| `mca_panel` | 33633-33637 | `mca,mca_panel` | ok |
| `mca_bc12_class` | 33639-33643 | `mca,bc12_class` | ok |
| `mca_qcom_subpmic_proxy` | 33645-33653 | `mca,qcom_subpmic` | ok |
| `mca_protocol_core` | 33655-33659 | `mca,protocol_core` | ok |
| `mca_protocol_pd_class` | 33661-33667 | `mca,protocol_pd` | ok |
| `mca_qcom_pd_protocol` | 33669-33673 | `mca,adsp_pd_protocol` | ok |
| `mca_protocol_qc_class` | 33675-33679 | `mca,protocol_qc` | ok |
| `mca_buckchg_jeita` | 33681-33699 | `mca,buckchg_jeita` | ok |
| `mca_buckchg_jeita_gbl_para` | 33701-33712 | (无) | (无) |
| `mca_buckchg_jeita_tmp_para` | 33714-33720 | (无) | (无) |
| `mca_buckchg_jeita_second_para` | 33722-33728 | (无) | (无) |
| `mca_strategy_buckchg_class` | 33730-33770 | `mca,strategy_buckchg` | ok |
| `mca_strategy_quick_charge` | 33772-33866 | `mca,quick_charger` | ok |
| `mca_quick_charge_batt_para_gbl` | 33868-33885 | (无) | (无) |
| `mca_strategy_pd_auth` | 33887-33891 | `mca,strategy_pd_auth` | ok |
| `strategy-fg` | 33893-33960 | `xiaomi,strategy_fg` | ok |
| `mca_strategy_basic_wireless_class` | 33962-34007 | `mca,basic_wireless` | disabled |
| `mca_strategy_quick_wireless_class` | 34009-34035 | `mca,quick_wireless` | disabled |
| `mca_quick_wireless_batt_para_gbl` | 34037-34043 | (无) | (无) |
| `mca_strategy_wireless_revchg_class` | 34045-34051 | `mca,wireless_revchg` | disabled |
| `mca_bmd` | 34077-34085 | `mca,bmd` | ok |
| `mca_path_control` | 34087-34114 | `mca,path_control` | ok |
| `mca_lpd_detect` | 34116-34120 | `mca,lpd_detect` | disabled |
| `smart_charge` | 34122-34136 | `xiaomi,smart_charge` | ok |
| `soc_limit` | 34138-34142 | `xiaomi,soc_limit` | ok |
| `mca_qcom_sysfs` | 34144-34148 | `mca,qcom_sysfs` | ok |
| `mca_business_misc` | 34150-34154 | `mca,business-misc` | disabled |
| `mca_business_battery` | 34156-34160 | `mca,business_battery` | ok |
| `mca_business_charger` | 34162-34168 | `mca,business_charger` | ok |
| `mca_platform_cp` | 34170-34176 | `mca,platform_cp` | ok |
| `mca_platform_loadsw` | 34178-34184 | `mca,platform_loadsw` | disabled |
| `mca_platform_wireless` | 34186-34190 | `mca,platform_wireless` | disabled |
| `mca_charge_interface` | 34192-34196 | `mca,charge_interface` | ok |
| `mca_charger_thermal` | 34198-34205 | `mca_charger_thermal` | ok |
| `mca_nu1652_fod_data` | 34207-34246 | `mca_nu1652_fod_data` | (无) |
| `mca_sc96281_fod_data` | 34248-34272 | `mca_sc96281_fod_data` | (无) |
| `charger_partition` | 34274-34278 | `xiaomi,charger_partition` | (无) |
| `mca_vbat_ovp_mon` | 34280-34289 | `mca,vbat_ovp_monitor` | ok |
| `mca_ibat_ocp_mon` | 34291-34297 | `mca,ibat_ocp_monitor` | disabled |
| `ut_test` | 34299-34318 | `charge,ut-test` | ok |

其中 `smart_charge`、`soc_limit`、`charger_partition`、`ut_test` 不是 `mca_*` 驱动节点（但属于小米充电相关节点，故一并列出）；`strategy-fg` 是小米 FG 策略节点。`xiaomi_fingerprint`（34320 行起）与充电无关，未列入。

### 4.2 CP 平台与 PD/VDM 协议节点

```dts
		mca_platform_cp {
			compatible = "mca,platform_cp";
			status = "ok";
			cp-num = <0x01>;
			cp-dir-list = "cp_master";
			phandle = <0x742>;
		};

		mca_protocol_pd_class {
			compatible = "mca,protocol_pd";
			status = "ok";
			support_mode = <0x04>;
			max_power = <0x64>;
			phandle = <0x728>;
		};

		mca_qcom_pd_protocol {
			compatible = "mca,adsp_pd_protocol";
			status = "ok";
			phandle = <0x729>;
		};

		mca_strategy_pd_auth {
			compatible = "mca,strategy_pd_auth";
			status = "ok";
			phandle = <0x732>;
		};
```

- `mca_platform_cp`：`cp-num=<1>`、`cp-dir-list="cp_master"`，即平台只配置一个 CP master 方向；phandle `0x742`。
- `mca_protocol_pd_class`：`support_mode=<4>`、`max_power=<0x64>`（十进制 100）；属性未标单位。
- `mca_qcom_pd_protocol`：compatible `mca,adsp_pd_protocol`；对应用户态模块 `qcom_adsp_pd_protocol.ko`（`description=qcom pd protocol`，depends `mca_adsp_glink,mca_log,mca_protocol_pd_class,mca_event`；strings 含 `mca,adsp_pd_protocol`、UVDM 状态名 `USBPD_UVDM_*`、`adsp_pd_protocol_request_vdm_cmd` 等）。
- `mca_strategy_pd_auth`：compatible `mca,strategy_pd_auth`；对应模块 `mca_pd_auth.ko`（`description=Xiaomi Sub Pmic Protocol`，depends 含 `mca_protocol_pd_class`、`mca_platform_buckchg_class`、`mca_charge_mievent`；strings 含 `mca,strategy_pd_auth`、`strategy_pd_auth_set_vdm_cmd`、`strategy_pd_auth_get_vdm_cmd`、`PD_AUTH_REQUEST_VDM_CMD`、`USBPD_UVDM_AUTHENTICATION` 等）。
- 该链路通过 `/soc/qcom,pmic_glink` 下的 `mca,adsp_glink`（compatible `mca,adsp_glink`，status ok，phandle `0x454`）与 ADSP 通信；`mca_adsp_glink.ko` 的 strings 含 `pmic_glink_register_client`、`pmic_glink_write`、`mca,adsp_glink`。详见 `pmic_glink_nodes.md`。 /* UNVERIFIED: mca_pd_auth 与 qcom_adsp_pd_protocol 通过 mca,adsp_glink 完成 VDM/PD 认证的具体运行时调用链，未在运行态（日志/抓包）确认 */

### 4.3 `mca_qcom_subpmic_proxy`（33645-33653，phandle `0x726`）

```dts
		mca_qcom_subpmic_proxy {
			compatible = "mca,qcom_subpmic";
			qcom,shutdown-voltage = <0xd16>;
			status = "ok";
			otg_boost_src = <0x00>;
			mi,support-cid = <0x01>;
			cid_gpio_int = <0x708>;
			phandle = <0x726>;
		};
```

- `qcom,shutdown-voltage = 0xd16 = 3350`；`otg_boost_src = 0`；`mi,support-cid = 1`；`cid_gpio_int = <0x708>`。
- `0x708` 经 phandle 解析为 `/soc/thermal-zones/pmih010x_lite_tz/trips/trip1`（16617-16622 行）：`temperature=<0x20f58=135000>`、`hysteresis=<0>`、`type="hot"`、`phandle=<0x708>`。它是 thermal trip 节点，并非 GPIO 控制器单元格（正常的 TLMM GPIO 应为 `<&tlmm pin flags>` 的多单元格形式）。属性名 `cid_gpio_int` 与值类型不一致。 /* UNVERIFIED: cid_gpio_int=<0x708> 指向 thermal trip1 的原因及驱动实际如何读取/使用该属性，未反编译 mca_qcom_subpmic_proxy.ko 验证 */

### 4.4 充电曲线/策略节点（关键属性）

#### 4.4.1 `mca_buckchg_jeita`（33681-33699，phandle `0x72b`）

```dts
		mca_buckchg_jeita {
			compatible = "mca,buckchg_jeita";
			vbat_high_hyst = <0x32>;
			vbat_low_hyst = <0x32>;
			vbat_low_cold_hyst = <0x32>;
			jeita_hot_termination_hyst = <0x14>;
			volt_para1 = "4200", "670", "4500", "450";
			volt_para2 = "4200", "900", "4500", "670";
			volt_para3 = "4200", "1350", "4500", "900";
			jeita_para = "-65535", "-9", "0", "0", "0", "4500", "344", "null", "-9", "3", ... (完整值见 raw 文件) ...;
			has-global-batt-para;
			para_n10_3 = "4200", "688", "4500", "535";
			para_3_8 = "4200", "1376", "4500", "1032";
			para_8_13 = "4200", "2064", "4500", "1376";
			para_13_18 = "4200", "8256", "4500", "6880";
			jeita_para_ffc = "18", "23", "2", "0", "12400", "4543", "1445", "null", ...;
			status = "ok";
			phandle = <0x72b>;
		};
```

数值：温度滞回 `0x32=50`（三个 hyst 属性）、`jeita_hot_termination_hyst=0x14=20`；`volt_para1..3` 为 `(起始电压, 电流, 目标电压, 目标电流)` 形式的数字字符串，本文只转录原值。`jeita_para`/`jeita_para_ffc` 为长字符串表，字段定义本文未验证。 /* UNVERIFIED: mca_buckchg_jeita 的 jeita_para、jeita_para_ffc、volt_para 字符串表的字段定义与单位未由驱动反编译逐项确认 */

#### 4.4.2 `mca_strategy_buckchg_class`（33730-33770，phandle `0x72f`）

| 属性 | DT 值 | 十进制换算 |
| --- | --- | --- |
| `support_multi_buck` | `<0>` | 0 |
| `in_dcp` / `in_pd` / `in_hvdcp` | `0x5dc` / `0x640` / `0x4b0` | 1500 / 1600 / 1200 |
| `in_hvdcp3` / `in_hvdcp3p5` | `0x640` / `0x640` | 1600 / 1600 |
| `in_cdp` / `in_sdp` / `in_float` | `0x384` / `0x1f4` / `0x3e8` | 900 / 500 / 1000 |
| `chg_dcp` / `chg_pd` / `chg_hvdcp` | `0x7d0` / `0xbb8` / `0xa28` | 2000 / 3000 / 2600 |
| `chg_hvdcp3` / `chg_hvdcp3p5` | `0xe10` / `0xe10` | 3600 / 3600 |
| `chg_cdp` / `chg_sdp` / `chg_float` | `0x384` / `0x1f4` / `0x3e8` | 900 / 500 / 1000 |
| `chg_batt_auth_failed` | `0x7d0` | 2000 |
| `ffc_temp_low` / `ffc_temp_high` | `0x14` / `0x30` | 20 / 48 |
| `pmic_fv_compensation` / `pmic_wls_fv_compensation` / `pmic_iterm_compensation` | `0` / `0` / `0x1e` | 0 / 0 / 30 |
| `allow_start_ffc_batt_soc_thr` | `0x5f` | 95 |
| `vusb_ovp_location` / `drop_fv_cycle` / `support_pps_100w` | `1` / `0` / `3` | 1 / 0 / 3 |
| `rev_req_vadp` | `<0x1a90 0x2328>` | 6800 / 9000 |
| `rev_vadp_valid_h` | `<0x1c20 0x23f0>` | 7200 / 9200 |
| `rev_vadp_valid_l` | `<0x1770 0x20d0>` | 6000 / 8400 |
| `sw_cv_fcc_step` / `sw_cv_fv_step` / `sw_cv_fcc_limit_buffer` | `0x32` / `5` / `0x14` | 50 / 5 / 20 |
| `support_reverse_quick_charge` / `ffc_terminated_by_cp` | 存在 / `1` | - / 1 |
| `curr_terminate_compensation` | `0x2bc` | 700 |

节点完整 DTS 见 `cp_nodes_raw.txt` 中 33629-34318 行摘录（或 `fdt.dts` 33730-33770）。上述数值单位未在 DT 标注；从属性名看是电流/电压类数值，本文不据此断言单位。

#### 4.4.3 `mca_strategy_quick_charge`（33772-33866，phandle `0x730`）

关键标量/布尔：

| 属性 | DT 值 | 十进制 | 说明 |
| --- | --- | --- | --- |
| `batt_type` / `cp_type` | `0` / `0` | 0 / 0 | 电池/CP 类型选择 |
| `min_vbat` / `max_vbat` / `recharge_vbat` | `0xbb8` / `0x1180` / `0x10fe` | 3000 / 4480 / 4350 | 电池电压门限 |
| `en_buck_parallel_chg` / `fv_hys_delta_mv` | `1` / `8` | 1 / 8 | 并行充电使能、满充迟滞 |
| `curr_terminate_ratio` | `0x78` | 120 | 终止电流比例 |
| `buck_icl_fcc_curr` | `<0x3e8 0xbb8>` | `<1000 3000>` | buck 输入/充电电流 |
| `die_temp_max` / `adp_temp_max` | `0x7d` / `0x7d` | 125 / 125 | 温度上限 |
| `support_mode` / `max_power` | `7` / `0x186a0` | 7 / 100000 | 支持模式位图、最大功率 |
| `qc_normal_charge_fv` | `0x119e` | 4510 | QC 正常充电满压 |
| `qc3_max_vbus_limit` / `qc3_max_ibus_limit` / `qc3_ibat_max_limit` | `0x251c` / `0x9c4` / `0x1388` | 9500 / 2500 / 5000 | QC3 限制 |
| `qc3p5_max_vbus_limit` / `qc3p5_max_ibus_limit` / `qc3p5_ibat_max_limit` | `0x2710` / `0x898` / `0x1130` | 10000 / 2200 / 4400 | QC3.5 限制 |
| `qc_taper_fcc_thr` / `qc_taper_soc_thr` | `0x960` / `0x64` | 2400 / 100 | 降流阈值 |
| `pps_taper_fcc_thr` | `0x960` | 2400 | PPS 降流阈值 |
| `quick_chg_fv_hys` | `1` | 1 | 快充满压迟滞 |
| `support_cp_vfc` / `support_curr_monitor` / `curr_monitor_time_s` | `1` / `1` / `0x78` | 1 / 1 / 120 | CP VFC、电流监控 |
| `cp_switch_pmic_th` / `use_buck_fcc_threshold` | `0x5dc` / `0x36b0` | 1500 / 14000 | CP 切换 PMIC 阈值、buck FCC 阈值 |
| `anti-overvoltage-strategy` | `1` | 1 | 防过压策略 |
| `effective-on-p-generation` | `1` | 1 | 代际开关 |
| `gl_third_pps_vbus_max` / `gl_third_pps_ibus_max` / `gl_third_pps_ibat_limit` | `0x4e20` / `0x1388` / `0x4e20` | 20000 / 5000 / 20000 | 第三方 PPS 限制 |

字符串/表属性：`drop_fcc_para`（"300","500",...）、`enable_cp_para`、`vfc_iout_fsw_map`、`batt_para`、`temp_para1`、`volt_para1`、`stage_para1`、`vstep_para`、`batt_para_atl` 等。本文只给出名称及可见部分，未解析每个字段语义。`curr_terminate_section=<0x7d0>`（2000）、`use_buck_fcc_threshold=<0x36b0>`（14000）、布尔属性 `use_buck_chg_once;`、`has-global-batt-para;`、`use-normal-interval;` 等也在该节点。 /* UNVERIFIED: mca_strategy_quick_charge 的 temp_para/volt_para/vstep_para/curr_terminate_section 等字符串表的字段含义未逐项验证，单位也未在 DT 标注 */

#### 4.4.4 `strategy-fg`（33893-33960，phandle `0x733`）

| 属性 | DT 值 | 十进制/说明 |
| --- | --- | --- |
| `bq,ignore-digest-debug;` / `bq,shutdown-delay-enable;` | 布尔 | - |
| `fg_type` / `terminated_by_cp` / `clear_CC_per_hundred` | `0` / `1` / `0` | FG 类型 0；由 CP 终止；不清零 |
| `vcutoff_shutdown_delay` / `vcutoff_sw` / `vcutoff_fw` | `0xb22` / `0xaf0` / `0xb22` | 2850 / 2800 / 2850 |
| `vterm_delta` / `support_fl4p0` | `7` / `0` | 7 / 关闭 FL4P0 |
| `report-full-rsoc` / `soc-proportion` / `soc-proportion-c` | `0x25e4` / `0x61` / `0x60` | 9700 / 97 / 96 |
| `weight` / `weight-global` | `<0x1c 0x14 0x0e>` / `<0x18 0x11 0x0e>` | `<28 20 14>` / `<24 17 14>` |
| `adapt_power` | `0x64` | 100 |
| `charge-full-design` / `charge-full-design-gl` | `0x1bbc` / `0x1842` | 7100 / 6210 |
| `model-name` / `model-name-global` | `"P11_7100mah_100w"` / `"P11_6210mah_100w"` | 与上面的 7100/6210 数值对应 |
| `fg_hightemp_vterm` | `0x1068` | 4200 |
| `support-lossless-rechg` / `lossless_rechg_cfg` | `1` / `<0x12 0x2f 0x12c>` | 18 / 47 / 300 |
| `support_dtpt` / `support_normal_force_full;` / `support_new_soc_smooth;` | `1` / 布尔 / 布尔 | - |
| `fast_force_full_vol_delta` / `drop_fv_cycle` | `0x1e` / `0` | 30 / 0 |
| `capacity_comp` / `capacity_comp_gl` | `0x68010` / `0` | 426000 / 0 |

其它 CC/DOD cutoff 相关：`support-cc-vcutoff;`、`support-vpack-low-shutdown;`、`support-dod-vcutoff;`、`cc_vcutoff_cfg`、`cc_para0..4`、`dod_vcutoff_cfg`、`dod_para0..4`、`cc_vcutoff_cfg_gl`、`cc_para0_gl..4_gl`、`dod_vcutoff_cfg_gl`、`dod_para0_gl..4_gl`、`support-cc-vcutoff-global;`、`support-dod-vcutoff-global;`、`extreme_cold_temp_compemsation`、`soc_decimal` 等。布尔属性拼写原文见 DTS（例如 `support-cc-vcutoff;` 无值）。

`charge-full-design` 的十进制数 7100/6210 与 `model-name` 字符串中的 `7100mah`/`6210mah` 一致，可作为数值含义的旁证；本文仍按 DT 数值原样记录，不另行推断单位。

#### 4.4.5 `mca_bmd`（34077-34085，phandle `0x739`）

```dts
		mca_bmd {
			compatible = "mca,bmd";
			status = "ok";
			btb_bmd_scheme = <0x03 0x01>;
			pinctrl-names = "default";
			pinctrl-0 = <0x694>;
			btb_gpio = <0x695 0x02 0x01>;
			phandle = <0x739>;
		};
```

- `pinctrl-0=<0x694>` → `/soc/qcom,spmi@c42d000/qcom,pmih010x@7/pinctrl@8800/slave_batt_det/slave_batt_det_default`（12459-12465 行）：`pins="gpio2"`、`function="gpio"`、`input-enable`、`bias-pull-up`。
- `btb_gpio = <0x695 0x02 0x01>`：`0x695` 为 `/soc/qcom,spmi@c42d000/qcom,pmih010x@7/pinctrl@8800`（`qcom,pmih010x-gpio`，`#gpio-cells=2`）的 phandle；GPIO 号为 `0x02`（GPIO2），flags `0x01`（按 Linux GPIO 绑定即 `GPIO_ACTIVE_LOW`）。同一 GPIO2 同时出现在 `slave_batt_det_default` 中。
- `btb_bmd_scheme=<3 1>` 为方案选择数组，本文未反编译 mca_bmd 驱动，语义未验证。 /* UNVERIFIED: mca_bmd 的 btb_gpio flags 在驱动中的实际解释（是否按 active-low 使用）及 btb_bmd_scheme 各元素含义未验证 */

#### 4.4.6 `mca_path_control`（34087-34114，phandle `0x73a`）及其它节点

`mca_path_control` 的主要属性为字符串表：`path_condition`（默认/充电输入/无线输入/反向/OTG 等路径号与名称映射）、`default_path`、`usbin_path`、`wlsin_path`、`wlsrev_path`、`otgin_path`、`wlsrev_usbin_path`、`wlsin_otgin_path`、`wlsrev_otgin_path`、`wlsin_vdd_path`、`wlsin_vdd_otgin_path`、各路径的 `*_ctrl` 表，以及 `control_scheme`、`ovpgate,cp_chip_role = <0>`。这些表为开关矩阵控制，本文未逐项解码其开关编码。

其它节点：

- `mca_vbat_ovp_mon`（34280-34289，phandle `0x74a`）：`vbat_ovp_threshold_ffc=<0x11e4=4580>`、`vbat_ovp_threshold_normal=<0x11b2=4530>`、`vbat_ovp_threshold_hys=<0xf=15>`、`vbat_ovp_recharge_delta=<0x32=50>`、`fg_type=<0>`、`status=ok`。
- `mca_ibat_ocp_mon`（34291-34297，phandle `0x74b`）：`fg_type=<1>`、`ocp_threshold=<0x8d9a00 0x360420>`、`status=disabled`。
- `mca_charger_thermal`（34198-34205，phandle `0x746`）：`support_wireless=<0>`、`wireless_phone_level=<0x0c=12>`、`wired_thermal` 为长数组（多档温度/电流配置），status=ok。
- `mca_business_battery`、`mca_business_charger`、`mca_charge_interface`、`mca_qcom_sysfs`、`mca_platform_cp`、`mca_bc12_class`、`mca_panel`、`mca_protocol_core`、`mca_protocol_qc_class` 状态均为 ok；`mca_business_misc`、`mca_platform_loadsw`、`mca_platform_wireless`、`mca_lpd_detect`、`mca_ibat_ocp_mon` 及三个 wireless strategy 节点为 disabled；这些禁用节点及其它属性未在本文展开。
- 为精简正文，`mca_business_*`、`mca_platform_loadsw/wireless`、`mca_qcom_sysfs`、`mca_nu1652_fod_data`、`mca_sc96281_fod_data`、`mca_buckchg_jeita_*para`、`mca_quick_charge_batt_para_gbl` 等节点的 DTS 原文可直接查 `re_drivers/dt/raw/cp_nodes_raw.txt` 的 33629-34318 行摘录。

### 4.5 用户态模块与 DT 节点的对应证据

- ROM 路径 `rom/unpacked/vendor_dlkm/lib/modules/` 中存在 48 个 `mca_*.ko` 文件（`ls | grep -c '^mca_.*\.ko$'` = 48）。`modules.load` 同时加载 `sc8581_sy6541.ko`（158 行）、`bq27z561.ko`（159 行）、`mitee_dlkm.ko`（380、526 行）；`mca_*.ko` 以及 mitee 都在 `vendor_dlkm/lib/modules/modules.load` 中。
- `mca_platform_cp_class.ko`、`mca_qcom_subpmic_proxy.ko` 等模块的 modinfo description 与 DT compatible 对应（如 `mca,qcom_subpmic`、`mca,platform_cp`）；`mca_adsp_glink.ko`、`mca_pd_auth.ko`、`qcom_adsp_pd_protocol.ko` 已在上文列证据。
- `sc8581_sy6541.ko` 的 depends 为 `mca_log,mca_event,mca_charge_mievent,mca_sysfs,mca_platform_cp_class,mca_hwid,mca_parse_dts`；DT 中的 `mca_hwid`、`mca_parse_dts` 是模块而非 DT 节点。
- 未在 `vendor_dlkm`/`odm`/`vendor` 中找到 SC8581 或 BQ27Z561 的固件文件（仅 .ko）；未发现独立的 mca 参数 dtbo/文本配置。 /* UNVERIFIED: 各 mca_* DT 节点与 48 个 mca_*.ko 模块之间未逐项做运行时绑定确认（本文只对关键节点给出静态匹配证据） */

## 5. UNVERIFIED 汇总

1. /* UNVERIFIED: Linux i2c 总线号 i2c-N 无法从 DT/dmesg 确认，需运行态 /sys/class/i2c-adapter 或启动日志 */
2. /* UNVERIFIED: /soc/.../sc8585_master@6e 与 sc8581_sy6541.ko 的实际运行时绑定未确认；实际芯片 device id 未知 */
3. /* UNVERIFIED: 本机实际 device id/芯片类型（0x61、0x81、0x85 或 SY6541）无法从静态 DT 确定，因此涉及类型分支的最终写入值需以运行态为准 */
4. /* UNVERIFIED: sc8581 阈值属性（bat/bus/usb/out/wpc/pmid2 的 OVP/UVP/OCP）的物理单位未在 DT 或驱动代码中明文给出 */
5. /* UNVERIFIED: bus-ovp-threshold 三个 DT 元素到运行时 mode 索引的映射，以及各类型下的完整 base/step 表，未能从当前反编译输出全部确认 */
6. /* UNVERIFIED: bus-ocp-threshold 三个 DT 元素与运行时索引 lVar15 的对应关系未确认；上表只给出各元素在对应分支下的换算值 */
7. /* UNVERIFIED: cid_gpio_int=<0x708> 指向 thermal trip1 的原因及驱动实际如何读取/使用该属性，未反编译 mca_qcom_subpmic_proxy.ko 验证 */
8. /* UNVERIFIED: mca_buckchg_jeita 的 jeita_para、jeita_para_ffc、volt_para 字符串表的字段定义与单位未由驱动反编译逐项确认 */
9. /* UNVERIFIED: mca_strategy_quick_charge 的 temp_para/volt_para/vstep_para/curr_terminate_section 等字符串表的字段含义未逐项验证，单位也未在 DT 标注 */
10. /* UNVERIFIED: bq27z561 属性（charge-full-design、soh_th、cycle_th、resistance-id、delta_soh_compesation 等）的语义与物理单位未由驱动反编译确认 */
11. /* UNVERIFIED: mca_pd_auth 与 qcom_adsp_pd_protocol 通过 mca,adsp_glink 完成 VDM/PD 认证的具体运行时调用链，未在运行态（日志/抓包）确认 */
12. /* UNVERIFIED: mca_bmd 的 btb_gpio flags 在驱动中的实际解释（是否按 active-low 使用）及 btb_bmd_scheme 各元素含义未验证 */
13. /* UNVERIFIED: 各 mca_* DT 节点与 48 个 mca_*.ko 模块之间未逐项做运行时绑定确认（本文只对关键节点给出静态匹配证据） */

正文中可能还有同类 UNVERIFIED 标记用于就地说明；实际计数以 `grep -c 'UNVERIFIED'` 为准。
