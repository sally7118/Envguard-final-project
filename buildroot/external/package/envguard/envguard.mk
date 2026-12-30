ENVGUARD_VERSION = 2.1
# the project root (envguard/) is two levels above the external tree
ENVGUARD_SITE = $(BR2_EXTERNAL_ENVGUARD_PATH)/../..
ENVGUARD_SITE_METHOD = local
ENVGUARD_DEPENDENCIES = libgpiod2

define ENVGUARD_BUILD_CMDS
	# "clean" first: an x86 envmond built on the PC in the source tree must
	# never be installed on the Pi
	$(MAKE) $(TARGET_CONFIGURE_OPTS) -C $(@D) clean all
endef

define ENVGUARD_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/envmond $(TARGET_DIR)/usr/bin/envmond
endef

$(eval $(generic-package))
