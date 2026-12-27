SUMMARY = "OneKVM RTSP protocol extension"
HOMEPAGE = "https://github.com/onekvm/onekvm-extension-rtsp"
LICENSE = "GPL-3.0-only & LGPL-3.0-or-later"
LIC_FILES_CHKSUM = "file://LICENSE;md5=1ebbd3e34237af26da5dc08a4e440464 \
                    file://LICENSES/live555-LGPL-3.0.txt;md5=e6a600fd5e1d9cbde2d983680233ad02"
PR = "r3"

ONEKVM_COMPONENT_GIT_URI ??= "git://github.com/onekvm/onekvm-extension-rtsp.git;protocol=https;branch=main"
ONEKVM_COMPONENT_SRCREV ??= ""
SRC_URI = "${ONEKVM_COMPONENT_GIT_URI}"
SRCREV = "${ONEKVM_COMPONENT_SRCREV}"

inherit cmake pkgconfig onekvm-extension

DEPENDS = "json-c live555 openssl"

ONEKVM_EXTENSION_ID = "rtsp"
ONEKVM_EXTENSION_API_VERSION = "2"
ONEKVM_EXTENSION_MANIFEST_TEMPLATE = "${S}/manifest.json.in"
RDEPENDS:${PN} += "onekvm-core (>= 0.1.0-r1) onekvm-extension-dedicated-account"

EXTRA_OECMAKE += " \
    -DCMAKE_INSTALL_PREFIX=${ONEKVM_EXTENSION_ROOT} \
    -DONEKVM_EXTENSION_VERSION=${PV} \
    -DONEKVM_EXTENSION_ARCH=${TARGET_ARCH} \
    -DONEKVM_BUILD_TESTS=ON \
"
