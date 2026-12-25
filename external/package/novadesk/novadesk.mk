################################################################################
#
# novadesk
#
################################################################################

NOVADESK_VERSION = 1.0
NOVADESK_SITE = $(BR2_EXTERNAL_NOVAOS_PATH)/package/novadesk/src
NOVADESK_SITE_METHOD = local
NOVADESK_LICENSE = MIT

define NOVADESK_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -o $(@D)/novadesk $(@D)/novadesk.c -lm
endef

define NOVADESK_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/novadesk $(TARGET_DIR)/sbin/novadesk
endef

$(eval $(generic-package))
