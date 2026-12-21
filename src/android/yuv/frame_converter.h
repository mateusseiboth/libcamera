/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026, Mateus Seiboth
 *
 * Convert RGB and greyscale frames to the YUV Android asks for
 */

#pragma once

#include <stdint.h>
#include <vector>

#include <libcamera/geometry.h>
#include <libcamera/pixel_format.h>
#include <libcamera/stream.h>

#include "libcamera/internal/mapped_framebuffer.h"

/*
 * Some cameras produce no YUV at all: the software ISP of the simple pipeline
 * handler gives RGB, and a greyscale sensor (an infrared camera) gives R8 or
 * R10. The HAL then makes every Android stream from one such libcamera stream:
 * crop the centre to the aspect ratio of the Android stream, scale, and convert
 * to NV12 with the full-range BT.601 (JFIF) matrix that Android's YUV_420_888
 * uses.
 */
class FrameConverter
{
public:
	static bool isSupported(const libcamera::PixelFormat &format);
	static libcamera::Rectangle centreCrop(const libcamera::Size &in,
					       const libcamera::Size &out);

	int configure(const libcamera::StreamConfiguration &inCfg,
		      const libcamera::Size &outSize);

	int convert(const libcamera::MappedFrameBuffer &source,
		    uint8_t *dstY, unsigned int dstStrideY,
		    uint8_t *dstUV, unsigned int dstStrideUV);

	const libcamera::Size &outputSize() const { return outSize_; }

private:
	int convertRgb(const uint8_t *src, uint8_t *dstY, unsigned int dstStrideY,
		       uint8_t *dstUV, unsigned int dstStrideUV);
	int convertGrey(const uint8_t *src, unsigned int srcStride,
			uint8_t *dstY, unsigned int dstStrideY,
			uint8_t *dstUV, unsigned int dstStrideUV);

	libcamera::PixelFormat format_;
	unsigned int inStride_ = 0;
	libcamera::Rectangle crop_;
	libcamera::Size outSize_;
	bool scaling_ = false;

	std::vector<uint8_t> scaled_;
	std::vector<uint8_t> grey_;
	std::vector<uint8_t> u_;
	std::vector<uint8_t> v_;
};
