TARGET := iphone:clang:latest:15.0
ARCHS := arm64e
INSTALL_TARGET_PROCESSES :=

include $(THEOS)/makefiles/common.mk

LIBRARY_NAME = vphone-systemhook-ext

vphone-systemhook-ext_FILES = src/SystemHookExt.c
vphone-systemhook-ext_CFLAGS = -Wall -Wextra -Werror -O2
vphone-systemhook-ext_LDFLAGS = -Wl,-reexport_library,SystemHook-vphone-orig.tbd
vphone-systemhook-ext_INSTALL_PATH = /usr/lib

include $(THEOS_MAKE_PATH)/library.mk

ROOTHIDE_STAGE := .theos/roothide-stage
ROOTHIDE_DEB := packages/com.ps.vphone-executable-injection_1.0.0_iphoneos-arm64e.deb
IOS_SDK := $(shell xcrun --sdk iphoneos --show-sdk-path)

.PHONY: roothide
roothide:
	@rm -rf $(ROOTHIDE_STAGE)
	@mkdir -p $(ROOTHIDE_STAGE)/DEBIAN \
		$(ROOTHIDE_STAGE)/usr/lib \
		$(ROOTHIDE_STAGE)/usr/libexec \
		$(ROOTHIDE_STAGE)/Library/LaunchDaemons \
		packages
	xcrun --sdk iphoneos clang -arch arm64e -isysroot $(IOS_SDK) \
		-miphoneos-version-min=15.0 -dynamiclib \
		-install_name @rpath/vphone-systemhook-ext.dylib \
		-Wall -Wextra -Werror -O2 \
		-Wl,-reexport_library,SystemHook-vphone-orig.tbd \
		-o $(ROOTHIDE_STAGE)/usr/lib/vphone-systemhook-ext.dylib \
		src/SystemHookExt.c
	strip -x $(ROOTHIDE_STAGE)/usr/lib/vphone-systemhook-ext.dylib
	ldid -S $(ROOTHIDE_STAGE)/usr/lib/vphone-systemhook-ext.dylib
	chmod 0755 $(ROOTHIDE_STAGE)/usr/lib/vphone-systemhook-ext.dylib
	cp layout/usr/libexec/vphone-executable-injection-sync $(ROOTHIDE_STAGE)/usr/libexec/
	chmod 0755 $(ROOTHIDE_STAGE)/usr/libexec/vphone-executable-injection-sync
	sed 's|/var/jb/usr/libexec|/usr/libexec|' \
		layout/Library/LaunchDaemons/com.ps.vphone-executable-injection.plist \
		> $(ROOTHIDE_STAGE)/Library/LaunchDaemons/com.ps.vphone-executable-injection.plist
	chmod 0644 $(ROOTHIDE_STAGE)/Library/LaunchDaemons/com.ps.vphone-executable-injection.plist
	sed 's/^Architecture: iphoneos-arm64$$/Architecture: iphoneos-arm64e/' control \
		> $(ROOTHIDE_STAGE)/DEBIAN/control
	cp layout/DEBIAN/postinst layout/DEBIAN/prerm $(ROOTHIDE_STAGE)/DEBIAN/
	chmod 0755 $(ROOTHIDE_STAGE)/DEBIAN/postinst $(ROOTHIDE_STAGE)/DEBIAN/prerm
	dpkg-deb -Zxz --root-owner-group -b $(ROOTHIDE_STAGE) $(ROOTHIDE_DEB)
