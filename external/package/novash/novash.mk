################################################################################
#
# novash
#
################################################################################

NOVASH_VERSION = 1.0
NOVASH_SITE = $(BR2_EXTERNAL_NOVAOS_PATH)/package/novash/src
NOVASH_SITE_METHOD = local
NOVASH_LICENSE = MIT

define NOVASH_BUILD_CMDS
	$(TARGET_CC) $(TARGET_CFLAGS) -O2 -o $(@D)/novash $(@D)/novash.c -lm
endef

define NOVASH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/novash $(TARGET_DIR)/sbin/novash
endef

$(eval $(generic-package))
