/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2021, Google Inc.
 * Copyright (C) 2026, Mateus Seiboth
 *
 * Allocate FrameBuffer from the platform's gralloc allocator
 *
 * Based on the generic allocator, which needs a gralloc 0 module that current
 * Android no longer has.
 */

#include <memory>
#include <span>
#include <vector>

#include <ui/GraphicBufferAllocator.h>

#include <libcamera/base/log.h>
#include <libcamera/base/shared_fd.h>
#include <libcamera/base/utils.h>

#include "libcamera/internal/formats.h"
#include "libcamera/internal/framebuffer.h"

#include "../camera_device.h"
#include "../frame_buffer_allocator.h"
#include "../hal_framebuffer.h"
#include "aosp_plane_layout.h"

using namespace libcamera;

LOG_DECLARE_CATEGORY(HAL)

namespace {
class AospFrameBufferData : public FrameBuffer::Private
{
	LIBCAMERA_DECLARE_PUBLIC(FrameBuffer)

public:
	AospFrameBufferData(buffer_handle_t handle,
			    std::span<const FrameBuffer::Plane> planes)
		: FrameBuffer::Private(planes), handle_(handle)
	{
		ASSERT(handle_);
	}

	~AospFrameBufferData() override
	{
		android::GraphicBufferAllocator::get().free(handle_);
	}

private:
	const buffer_handle_t handle_;
};
} /* namespace */

class PlatformFrameBufferAllocator::Private : public Extensible::Private
{
	LIBCAMERA_DECLARE_PUBLIC(PlatformFrameBufferAllocator)

public:
	Private(CameraDevice *const cameraDevice)
		: cameraDevice_(cameraDevice)
	{
	}

	~Private() override = default;

	std::unique_ptr<HALFrameBuffer>
	allocate(int halPixelFormat, const libcamera::Size &size, uint32_t usage);

private:
	const CameraDevice *const cameraDevice_;
};

std::unique_ptr<HALFrameBuffer>
PlatformFrameBufferAllocator::Private::allocate(int halPixelFormat,
						const libcamera::Size &size,
						uint32_t usage)
{
	buffer_handle_t handle = nullptr;
	uint32_t stride = 0;

	android::status_t ret = android::GraphicBufferAllocator::get().allocate(
		size.width, size.height, halPixelFormat, 1, usage, &handle,
		&stride, "libcamera");
	if (ret != android::OK || !handle) {
		LOG(HAL, Error) << "Failed buffer allocation: " << ret;
		return nullptr;
	}

	const PixelFormat pixelFormat =
		cameraDevice_->capabilities()->toPixelFormat(halPixelFormat);
	const PixelFormatInfo &info = PixelFormatInfo::info(pixelFormat);
	if (!info.isValid() || handle->numFds < 1) {
		LOG(HAL, Error) << "Unusable buffer for " << pixelFormat;
		android::GraphicBufferAllocator::get().free(handle);
		return nullptr;
	}

	/* The allocator reports the stride of the first plane in pixels. */
	const unsigned int strideBytes = info.stride(stride, 0, 1);
	const std::vector<AospPlaneLayout> layouts =
		aospPlaneLayouts(handle, pixelFormat, size, strideBytes);

	SharedFD fd{ handle->data[0] };
	std::vector<FrameBuffer::Plane> planes(layouts.size());
	for (auto [i, plane] : utils::enumerate(planes)) {
		plane.fd = fd;
		plane.offset = layouts[i].offset;
		plane.length = layouts[i].size;
	}

	return std::make_unique<HALFrameBuffer>(
		std::make_unique<AospFrameBufferData>(handle, planes), handle);
}

PUBLIC_FRAME_BUFFER_ALLOCATOR_IMPLEMENTATION
