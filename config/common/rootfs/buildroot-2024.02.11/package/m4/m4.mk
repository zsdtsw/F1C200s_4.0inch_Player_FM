################################################################################
#
# m4
#
################################################################################

# 1.4.19 在本机 glibc 2.35 下 configure conftest 会踩 isblank 冲突导致 exit 77,
# 升到 1.4.21 规避. 此文件放 cfg/ 作为权威源, build.sh 每次叠加覆盖 SDK 树,
# 避免 -c 清 SDK 后版本回退.
M4_VERSION = 1.4.21
M4_SOURCE = m4-$(M4_VERSION).tar.xz
M4_SITE = $(BR2_GNU_MIRROR)/m4
M4_LICENSE = GPL-3.0+
M4_LICENSE_FILES = COPYING

$(eval $(host-autotools-package))
