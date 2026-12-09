# SPDX-License-Identifier: CC0-1.0

# The aosp platform builds inside the Android tree, against the platform's own
# libhardware, libcutils, liblog and libcamera_metadata headers.
if get_option('android_platform') == 'aosp'
    android_includes = []
else
    android_includes = ([
        include_directories('hardware/libhardware/include/'),
        include_directories('metadata/'),
        include_directories('system/core/include'),
    ])
endif
