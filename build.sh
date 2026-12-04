#!/usr/bin/env bash
# 解压 F1C200s SDK 源码包到 FW_project/SDK，作为固件构建的第一步。
#
# 压缩包：F1C200s_SDK/SDK.tar.gz（可用 SDK_TARBALL 覆盖）
# 解压到：FW_project/SDK/{uboot,kernel,rootfs}
#
# 用法：
#   ./build.sh                      # 解压 SDK（已解压且包哈希一致则跳过）
#   ./build.sh clean                # 清空 FW_project/SDK
#   FORCE=1 ./build.sh              # 强制重新解压
#   SDK_TARBALL=... ./build.sh      # 指定其他 SDK 压缩包
#
# 可用环境变量：
#   SDK_TARBALL / FORCE

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
FW_DIR="$(cd "$PROJECT_DIR/.." && pwd)"
SDK_ROOT="$(cd "$FW_DIR/.." && pwd)"

SDK_DIR="$FW_DIR/SDK"
SDK_TARBALL="${SDK_TARBALL:-$SDK_ROOT/SDK.tar.gz}"
STAMP_FILE="$SDK_DIR/.sdk_sha256"

SDK_TOP_DIRS=(uboot kernel rootfs)

log() { printf '[build.sh] %s\n' "$*" >&2; }
die() { printf '[build.sh] 错误：%s\n' "$*" >&2; exit 1; }

clean_sdk() {
    case "$SDK_DIR" in
        */SDK) ;;
        *) die "拒绝清理非法路径：$SDK_DIR" ;;
    esac

    if [ -d "$SDK_DIR" ] && [ -n "$(ls -A "$SDK_DIR" 2>/dev/null)" ]; then
        rm -rf "$SDK_DIR"
        mkdir -p "$SDK_DIR"
        log "已清空：$SDK_DIR"
    else
        log "没有需要清理的内容"
    fi
}

tarball_sha256() {
    sha256sum "$1" | cut -d' ' -f1
}

sdk_ready() {
    local expected_sha="$1"
    local dir

    [ -f "$STAMP_FILE" ] || return 1
    [ "$(cat "$STAMP_FILE")" = "$expected_sha" ] || return 1

    for dir in "${SDK_TOP_DIRS[@]}"; do
        [ -d "$SDK_DIR/$dir" ] || return 1
    done
}

extract_sdk() {
    local sha start_time end_time dir

    [ -f "$SDK_TARBALL" ] || die "找不到 SDK 压缩包：$SDK_TARBALL"
    command -v tar >/dev/null 2>&1 || die "未找到 tar"
    command -v sha256sum >/dev/null 2>&1 || die "未找到 sha256sum"

    sha="$(tarball_sha256 "$SDK_TARBALL")"

    if [ "${FORCE:-0}" != "1" ] && sdk_ready "$sha"; then
        log "SDK 已解压，跳过（sha256 $sha）"
        return 0
    fi

    log "解压 SDK：$SDK_TARBALL"
    log "压缩包 sha256：$sha"

    rm -rf "$SDK_DIR"
    mkdir -p "$SDK_DIR"

    start_time="$(date +%s)"
    tar -xzf "$SDK_TARBALL" -C "$SDK_DIR" || die "解压失败"
    end_time="$(date +%s)"

    for dir in "${SDK_TOP_DIRS[@]}"; do
        [ -d "$SDK_DIR/$dir" ] || die "解压结果缺少目录：$SDK_DIR/$dir"
    done

    printf '%s\n' "$sha" > "$STAMP_FILE"
    log "解压完成，用时 $((end_time - start_time)) 秒"
}

finish() {
    log "SDK 就绪：$SDK_DIR"
    log "顶层目录：${SDK_TOP_DIRS[*]}"
}

case "${1:-build}" in
    build)
        ;;
    clean)
        clean_sdk
        exit 0
        ;;
    *)
        die "未知命令：$1（可用：build、clean）"
        ;;
esac

extract_sdk
finish
