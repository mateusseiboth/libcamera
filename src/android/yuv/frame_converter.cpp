/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026, Mateus Seiboth
 *
 * Convert RGB and greyscale frames to the YUV Android asks for
 */

#include "frame_converter.h"

#include <libyuv/convert_from_argb.h>
#include <libyuv/planar_functions.h>
#include <libyuv/scale.h>
#include <libyuv/scale_argb.h>

#include <libcamera/base/log.h>

#include <libcamera/formats.h>

using namespace libcamera;

LOG_DECLARE_CATEGORY(YUV)

namespace {

/* libyuv names the byte order in memory backwards: its ABGR is R, G, B, A. */
bool isRgbOrder(const PixelFormat &format)
{
	return format == formats::ABGR8888 || format == formats::XBGR8888;
}

bool isRgb(const PixelFormat &format)
{
	return isRgbOrder(format) ||
	       format == formats::ARGB8888 || format == formats::XRGB8888;
}

} /* namespace */

/* The largest centred rectangle of \a in with the aspect ratio of \a out. */
Rectangle FrameConverter::centreCrop(const Size &in, const Size &out)
{
	Size crop = in;

	if (static_cast<uint64_t>(in.width) * out.height >
	    static_cast<uint64_t>(out.width) * in.height)
		crop.width = static_cast<uint64_t>(in.height) * out.width / out.height;
	else
		crop.height = static_cast<uint64_t>(in.width) * out.height / out.width;

	crop.width &= ~1u;
	crop.height &= ~1u;

	return Rectangle(((in.width - crop.width) / 2) & ~1u,
			 ((in.height - crop.height) / 2) & ~1u, crop);
}

bool FrameConverter::isSupported(const PixelFormat &format)
{
	return isRgb(format) || format == formats::R8 || format == formats::R10;
}

int FrameConverter::configure(const StreamConfiguration &inCfg, const Size &outSize)
{
	if (!isSupported(inCfg.pixelFormat)) {
		LOG(YUV, Error) << "Cannot convert " << inCfg.pixelFormat;
		return -EINVAL;
	}

	if (outSize.width > inCfg.size.width || outSize.height > inCfg.size.height ||
	    outSize.width % 2 || outSize.height % 2) {
		LOG(YUV, Error) << "Cannot make " << outSize << " from "
				<< inCfg.size;
		return -EINVAL;
	}

	format_ = inCfg.pixelFormat;
	inStride_ = inCfg.stride;
	outSize_ = outSize;
	crop_ = centreCrop(inCfg.size, outSize);

	scaling_ = crop_.size() != outSize_;
	scaled_.resize(scaling_ && isRgb(format_) ? outSize_.width * outSize_.height * 4 : 0);
	grey_.resize(format_ == formats::R10 ? crop_.width * crop_.height : 0);
	u_.resize(isRgb(format_) ? outSize_.width / 2 * outSize_.height / 2 : 0);
	v_.resize(u_.size());

	LOG(YUV, Debug) << "Converting " << format_ << " " << crop_
			<< " of " << inCfg.size << " to NV12 " << outSize_;

	return 0;
}

int FrameConverter::convert(const MappedFrameBuffer &source,
			    uint8_t *dstY, unsigned int dstStrideY,
			    uint8_t *dstUV, unsigned int dstStrideUV)
{
	const unsigned int bytesPerPixel = isRgb(format_) ? 4 : format_ == formats::R10 ? 2 : 1;
	const uint8_t *src = source.planes()[0].data() + crop_.y * inStride_ +
			     crop_.x * bytesPerPixel;

	if (isRgb(format_))
		return convertRgb(src, dstY, dstStrideY, dstUV, dstStrideUV);

	if (format_ == formats::R8)
		return convertGrey(src, inStride_, dstY, dstStrideY, dstUV, dstStrideUV);

	/* R10: 10 bits in 16, down to 8 bits first. */
	libyuv::Convert16To8Plane(reinterpret_cast<const uint16_t *>(src),
				  inStride_ / 2, grey_.data(), crop_.width,
				  16384, crop_.width, crop_.height);
	return convertGrey(grey_.data(), crop_.width, dstY, dstStrideY,
			   dstUV, dstStrideUV);
}

int FrameConverter::convertRgb(const uint8_t *src, uint8_t *dstY,
			       unsigned int dstStrideY, uint8_t *dstUV,
			       unsigned int dstStrideUV)
{
	const int width = outSize_.width;
	const int height = outSize_.height;
	unsigned int stride = inStride_;

	/* Scaling works per byte, so the channel order does not matter. */
	if (scaling_) {
		int ret = libyuv::ARGBScale(src, stride, crop_.width, crop_.height,
					    scaled_.data(), width * 4, width, height,
					    libyuv::kFilterBilinear);
		if (ret)
			return -EINVAL;

		src = scaled_.data();
		stride = width * 4;
	}

	const int halfWidth = width / 2;
	int ret = isRgbOrder(format_)
			  ? libyuv::ABGRToJ420(src, stride, dstY, dstStrideY,
					       u_.data(), halfWidth, v_.data(), halfWidth,
					       width, height)
			  : libyuv::ARGBToJ420(src, stride, dstY, dstStrideY,
					       u_.data(), halfWidth, v_.data(), halfWidth,
					       width, height);
	if (ret)
		return -EINVAL;

	libyuv::MergeUVPlane(u_.data(), halfWidth, v_.data(), halfWidth,
			     dstUV, dstStrideUV, halfWidth, height / 2);

	return 0;
}

int FrameConverter::convertGrey(const uint8_t *src, unsigned int srcStride,
				uint8_t *dstY, unsigned int dstStrideY,
				uint8_t *dstUV, unsigned int dstStrideUV)
{
	if (!scaling_) {
		libyuv::CopyPlane(src, srcStride, dstY, dstStrideY,
				  outSize_.width, outSize_.height);
	} else {
		int ret = libyuv::ScalePlane(src, srcStride, crop_.width, crop_.height,
					     dstY, dstStrideY, outSize_.width,
					     outSize_.height, libyuv::kFilterBilinear);
		if (ret)
			return -EINVAL;
	}

	/* No colour: both chroma samples at the middle. */
	libyuv::SetPlane(dstUV, dstStrideUV, outSize_.width, outSize_.height / 2, 128);

	return 0;
}
