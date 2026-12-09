/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2020, Google Inc.
 *
 * JPEG Post Processor
 */

#pragma once

#include <memory>
#include <vector>

#include "../post_processor.h"
#include "../yuv/frame_converter.h"
#include "encoder_libjpeg.h"
#include "thumbnailer.h"

#include <libcamera/geometry.h>

class CameraDevice;

class PostProcessorJpeg : public PostProcessor
{
public:
	PostProcessorJpeg(CameraDevice *const device);

	int configure(const libcamera::StreamConfiguration &incfg,
		      const libcamera::StreamConfiguration &outcfg) override;
	void process(Camera3RequestDescriptor::StreamBuffer *streamBuffer) override;

private:
	int encodeConverted(Camera3RequestDescriptor::StreamBuffer *streamBuffer,
			    std::span<const uint8_t> exifData, unsigned int quality);
	void generateThumbnail(const libcamera::FrameBuffer &source,
			       const libcamera::Size &targetSize,
			       unsigned int quality,
			       std::vector<unsigned char> *thumbnail);

	CameraDevice *const cameraDevice_;
	std::unique_ptr<Encoder> encoder_;
	libcamera::Size streamSize_;
	EncoderLibJpeg thumbnailEncoder_;
	Thumbnailer thumbnailer_;

	/* Sources without YUV are converted to NV12 first, without thumbnail. */
	std::unique_ptr<FrameConverter> converter_;
	EncoderLibJpeg convertedEncoder_;
	std::vector<uint8_t> converted_;
};
