# F1C200s_4.0inch_Player_FM

基于 F1C200s 的 4.0 寸方屏音乐播放器固件配置工程。

## 目录

| 路径 | 说明 |
|---|---|
| `FM_project/SDK/` | `SDK.tar.gz` 解压出的 SDK 源码（`uboot`、`kernel`、`rootfs`），只读 |
| `FM_project/_build_/` | 中间文件：`dl/` 下载缓存、`<板型>/{uboot,kernel,rootfs}`、`rootfs_overlay` |
| `FM_project/_output_/` | 最终固件：`f1c200s_nand.img`、`f1c200s_sdcard.img`、`zImage`、DTB、`rootfs.tar/ubi` |
| `config/common/` | 共享的 SDK 完整文件覆盖（目录镜像 SDK 内部路径） |
| `config/<板型>/` | 板型独有的完整文件覆盖 + `board.conf` |
| `config/board_selection` | 当前板型 |
| `patch/` | 已废弃，不参与构建 |

## 定制规则

改 SDK 源码、defconfig、Kconfig、DTS 或第三方库时，**不在 `SDK/` 里直接改**：

1. 从 `SDK/` 复制该文件到 `config/common/<SDK 相对路径>`（全板型共享）或
   `config/<板型>/<SDK 相对路径>`（仅该板型）。
2. 只编辑 `config/` 下的副本。
3. `build.sh` 每次构建先叠加 `config/` 到 `SDK/`，再逐文件 `cmp` 校验，不一致立即中止。

不生成 patch。`patch/` 目录不再参与构建，只保留外部工具用的历史补丁。

## 构建

```bash
./build.sh                  # 解压 + 叠加 + uboot + kernel + rootfs + 打包
./build.sh build            # 跳过解压，其余同上
./build.sh uboot            # 只编 U-Boot
./build.sh kernel           # 只编 kernel
./build.sh rootfs           # 只编 rootfs（首次含工具链，最慢）
./build.sh images           # 只汇总并打包
./build.sh select <板型>    # 切换 config/ 下的板型目录
./build.sh deps             # 只检查并补齐环境依赖
./build.sh clean            # 删除 _build_ 与 _output_ 产物，保留 SDK/
./build.sh distclean        # 删除 SDK/、_build_、_output_
```

环境检查与自动补齐：

- 主机工具缺失时优先用 `sudo apt-get install -y` 自动安装（无免密 sudo 则打印命令退出）；
  `INSTALL_DEPS=0 ./build.sh` 可只打印不安装。
- 交叉工具链缺失时自动下载 Linaro 7.4.1（默认清华 TUNA 镜像，约 104 MiB），校验 xz 魔数后解压到
  `_build_/toolchain/`；也可用 `TOOLCHAIN_URL` 指定地址，或用 `CROSS_COMPILE` 指向已有工具链。
- `SDK.tar.gz` 缺失时调用仓库根目录的 `download_SDK.sh` 从上游拉取源码并打包；
  也可用 `SDK_URL` 直接指定下载地址。

常用环境变量：

```bash
JOBS=8 ./build.sh               # 并行任务数，默认 nproc
FORCE=1 ./build.sh              # 强制重新解压 SDK
SDK_TARBALL=... ./build.sh      # 指定其他 SDK 压缩包
CROSS_COMPILE=... ./build.sh    # 指定已有的交叉工具链前缀
INSTALL_DEPS=0 ./build.sh       # 缺少主机工具时只提示，不自动安装
```

## 板型

`config/` 下按“存储+屏+触摸”组合命名：

| 板型 | 状态 |
|---|---|
| `w25n01gv+dxwy+ft5x06` | 可构建（SPI NAND，默认） |
| `sdcard+dxwy+ft5x06` | 可构建（SD 卡） |
| `w25n02kv+dxwy+ft5x06` | 未配置，缺 W25N02KV 参数 |
| `w25n01gv+st7701s+gt911` | 未配置，缺 ST7701S/GT911 的 DTS 与 defconfig |
| `sdcard+st7701s+gt911` | 未配置，同上 |
| `w25n02kv+st7701s+gt911` | 未配置，同上 |

未配置的板型 `board.conf` 只有说明文字，`build.sh` 检测到关键变量为空会直接报错。

## 产物

`_output_/` 中的固件文件：

| 文件 | 说明 |
|---|---|
| `f1c200s_nand.img` | SPI NAND 整片镜像（SPL@0x0、U-Boot@0x20000、zImage@0x100000、DTB@0x8c0000、rootfs.ubi@0x900000） |
| `f1c200s_sdcard.img` | SD 卡镜像（SPL@8KiB、ext4 根分区从 1MiB 开始） |
| `u-boot-sunxi-with-spl.bin`、`sunxi-spl.bin`、`u-boot.img` | U-Boot 产物 |
| `zImage`、`<板型 DTB>` | kernel 产物 |
| `rootfs.tar`、`rootfs.ubi` | 根文件系统（NAND 板型有 ubi） |

## 支持

本工程是本人利用业余时间摸索完成的，前后投入了不少时间和精力，也花了一些钱。如果它对你有所帮助，欢迎点个 Star；有余力的话，也可以扫码赞赏支持，让我有条件和动力继续维护下去。

当然，什么都不做也完全没有影响。工程完全开放，不搞任何隐藏付费，祝你使用愉快。

<div align="center">

| 微信 | 支付宝 |
|:---:|:---:|
| &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;<img src="asset_for_README/pay_to_shemesh-weixin.jpg" width="220" alt="微信收款码">&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; | &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;<img src="asset_for_README/pay_to_shemesh-zhifubao.jpg" width="220" alt="支付宝收款码">&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; |

</div>

