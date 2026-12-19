# Workspace cleanup — 2026-12-18

只清理了可验证的重复/归档文件与旧 phase `work` 中的重复内容；未触碰 v18/v19/v20 最终镜像与 evidence，未改动任何源码、DTB、内核或模块。实际操作清单见 [WORKSPACE_CLEANUP_2026-12-18.tsv](/home/kokomi/projects/k90kernel/WORKSPACE_CLEANUP_2026-12-18.tsv)。

## 空间变化

- WSL 根分区 `df`：清理前 187G used / 770G avail；清理后 **173G used / 783G avail**（约释放 **14.6GB / 13.6GiB**）。
- `du` 目录变化：`out_phase2_boot` 13G → **8.8G**；`out_phase1_boot` 1.2G → **732M**；`rom` 42G → **33G**；`re_drivers/tools` 约 1.9G → **1.2G**。

## 已执行

1. **删除 `rom/payload.bin`**（9,440,059,309 B，SHA256 `449d02c7a45d516cb442efa45eaf1d296fe987de98d6f5b313761d3eb853af7d`）。
   - 与 OTA zip 内的 `payload.bin` 完全相同（zip 条目 CRC32 `ec372e57`，Stored 无压缩）；OTA zip 保留。
   - 需要时恢复：`unzip -p rom/annibale-ota_full-OS4.0.7.0.XPKCNXM-user-17.0-a54fa9e0f5.zip payload.bin > rom/payload.bin`。
2. **删除工具归档**：`re_drivers/tools/ghidra_12.2.zip`（569,712,708 B）与 `re_drivers/tools/jdk25.tar.gz`（141,362,230 B）。
   - 解压目录 `ghidra_12.2_PUBLIC/` 与 `jdk25/` 均在，工具仍可用；需要重装时重新下载归档。
3. **rawdump 去重**：`phase2c_v16_capture/rawdump_v16.bin` 改为指向 `phase2c_v15_capture/rawdump_v15.bin` 的硬链接（两者原 SHA256 均为 `fd669ce5a69c3749f482d9944444f0c76fff85535952003748699831640d0806`，314,572,800 B）。两个路径都保留，内容相同；释放 300MiB。
4. **旧 phase `work` 去重**：在 `out_phase1_boot` / `out_phase2_boot` 下，将 45 组相同内容（≥10MB）的 **134 个旧 work 文件**替换为指向同一 inode 的硬链接；共涉及约 4.4GB 的重复块。
   - 保护当前 phase `phase2c_v17`、`phase2c_v18`、`phase2c_v19`、`phase2c_v20`：这些目录下的文件没有被替换（只作为 keeper），顶层最终镜像、evidence、报告完全未动。
   - 主要重复：stock `vendor_ramdisk00.cpio`（84.5MB ×19）、`vendor_ramdisk00`（36.3MB ×38）、`ufs_ffu.ko`（26.7MB ×19），以及各 phase 的 `vendor_ramdisk*.cpio` / `verify_vendor` 副本。
   - 硬链接文件内容不变、sha256 不变；旧 work 路径仍可读（只是与 keeper 共享 inode）。

## 验证

- `payload.bin`、`ghidra_12.2.zip`、`jdk25.tar.gz` 已不存在；OTA zip 和两个解压目录仍在。
- rawdump v15/v16：inode 相同（`728997`，nlink=2），sha256 仍为 `fd669ce5...`。
- 135 个 hardlink 动作（含 rawdump）的 inode 关联校验通过；当前 phase 文件未被替换。
- 历史基线哈希未变：boot v18 `5eddba5313c774cb2110f15e31b8f3d5c625659033ff04143c725057ea0291e0`、vendor_boot v18 `c3dbc92bf6c65b659b55ced622521e940c9a81fb0565cac274ba95abc0522ec8`、vendor_dlkm v7 `a0c33331e622cb981d19eadc55e2a7237352fa783003c002702d8675d45833eb`、vendor_dlkm v8 `8887ba8bf8d1caa2fce501b61a3c864eb38777ddfe2ec3e3688ceff88387d06f`、battery candidate `5bf70cccaa406e00fbaedab6b3b082b07e7ef2a31e4b35727351d72dbf8383ec`；v20 三张镜像哈希与 v18/v8 相同。
- 未修改 `msm_kgsl.ko`、v13–v18 回归项、KernelSU 3.3.1，未触碰 `init_boot`/`vbmeta*`/`dtbo` 等禁改分区。

## 未清理 / 仍可继续评估

- `rom/out` + `rom/out_bringup` + `rom/patched_bringup`：约 6.7G，可由 `rom/scripts` 重建；需确认没有手工修改/未归档的 ROM 工作产物后再删。
- `rom/extracted_imgs` + `rom/unpacked`：约 17.4G，可从 OTA zip 重新提取；会失去离线参考镜像/解包目录，未擅自删除。
- 旧 phase `work` 中未被去重的唯一内容：保留；若确定不再复验旧 phase，可进一步删除旧 `work` 目录。
- `kernel_work/android17-6.18/prebuilts/rust-toolchain/linux-x86/1.91.1.p2` 与 `1.91.1.p4`（约 4.0G）：内核配置实际用 p5，p3 被 GBL/KernelSU 脚本引用；p2/p4 未发现引用，但属于 prebuilts，删除前需确认其它目标。
- `prebuilts/clang/.../clang-r584948c`（约 3.5G）：内核用 r596125；r584948c 被 GBL 和旧 KernelSU 构建脚本引用，未动。
- `kernel_work/rt`（525M）：被 `audit/stock_image_layout.txt` 引用，属于 stock image 分析工作目录，保留。
