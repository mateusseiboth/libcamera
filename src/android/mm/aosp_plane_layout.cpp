/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026, Mateus Seiboth
 *
 * Plane layouts of gralloc buffers, from the platform's mapper
 */

#include "aosp_plane_layout.h"

#include <ui/GraphicBufferMapper.h>

#include <libcamera/base/log.h>

#include "libcamera/internal/formats.h"

using namespace libcamera;

LOG_DECLARE_CATEGORY(HAL)

namespace {

std::vector<AospPlaneLayout> packedLayouts(const PixelFormat &pixelFormat,
					   const Size &size, unsigned int stride)
{
	const PixelFormatInfo &info = PixelFormatInfo::info(pixelFormat);
	std::vector<AospPlaneLayout> layouts(info.numPlanes());
	unsigned int offset = 0;

	for (unsigned int i = 0; i < layouts.size(); i++) {
		const unsigned int planeStride = stride
						 ? stride * info.planes[i].bytesPerGroup /
							   info.planes[0].bytesPerGroup
						 : info.stride(size.width, i, 1);
		const unsigned int planeSize = info.planeSize(size.height, i, planeStride);

		layouts[i] = { planeStride, offset, planeSize };
		offset += planeSize;
	}

	return layouts;
}

} /* namespace */

std::vector<AospPlaneLayout> aospPlaneLayouts(buffer_handle_t handle,
					      const PixelFormat &pixelFormat,
					      const Size &size, unsigned int stride)
{
	const PixelFormatInfo &info = PixelFormatInfo::info(pixelFormat);
	std::vector<android::ui::PlaneLayout> mapperLayouts;

	android::status_t ret =
		android::GraphicBufferMapper::get().getPlaneLayouts(handle, &mapperLayouts);
	if (ret != android::OK || mapperLayouts.size() != info.numPlanes()) {
		LOG(HAL, Debug)
			<< "No plane layout from the mapper for " << pixelFormat
			<< " (" << ret << ", " << mapperLayouts.size()
			<< " planes), assuming packed planes";
		return packedLayouts(pixelFormat, size, stride);
	}

	std::vector<AospPlaneLayout> layouts;
	layouts.reserve(mapperLayouts.size());
	for (const android::ui::PlaneLayout &layout : mapperLayouts)
		layouts.push_back({
			static_cast<unsigned int>(layout.strideInBytes),
			static_cast<unsigned int>(layout.offsetInBytes),
			static_cast<unsigned int>(layout.totalSizeInBytes),
		});

	return layouts;
}
