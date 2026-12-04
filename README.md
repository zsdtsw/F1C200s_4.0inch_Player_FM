# F1C200s_4.0inch_Player_FW
基于F1C200s的4.0寸方屏音乐播放器的固件配置工程

## 目录

| 路径 | 说明 |
|---|---|
| `FW_project/SDK/` | 由 `SDK.tar.gz` 解压出的 SDK 源码（`uboot`、`kernel`、`rootfs`） |
| `FW_project/_build_/` | 编译中间文件 |
| `FW_project/_output_/` | 固件产物 |

## 解压 SDK

```bash
./build.sh
```

脚本会：

- 从 `F1C200s_SDK/SDK.tar.gz` 解压到 `FW_project/SDK`
- 记录压缩包 sha256，已解压且哈希一致时跳过，不重复解压
- 校验解压结果包含 `uboot`、`kernel`、`rootfs`

常用选项：

```bash
./build.sh clean                # 清空 FW_project/SDK
FORCE=1 ./build.sh              # 强制重新解压
SDK_TARBALL=... ./build.sh      # 指定其他 SDK 压缩包
```

当前阶段只做 SDK 解压，固件编译步骤后续补充。
