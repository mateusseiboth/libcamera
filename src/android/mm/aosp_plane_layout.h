/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2026, Mateus Seiboth
 *
 * Plane layouts of gralloc buffers, from the platform's mapper
 */

#pragma once

#include <vector>

#include <hardware/camera3.h>

#include <libcamera/geometry.h>
#include <libcamera/pixel_format.h>

struct AospPlaneLayout {
	unsigned int stride;
	unsigned int offset;
	unsigned int size;
};

/*
 * The layout of each plane of \a handle, as libcamera numbers the planes of
 * \a pixelFormat. Gralloc pads lines and planes as the GPU and the display want
 * them, so the layout comes from the mapper. When the mapper cannot tell, the
 * planes are assumed packed one after the other, \a stride bytes per line of
 * the first plane (0 for the format's own minimum).
 */
std::vector<AospPlaneLayout> aospPlaneLayouts(buffer_handle_t handle,
					      const libcamera::PixelFormat &pixelFormat,
					      const libcamera::Size &size,
					      unsigned int stride);
