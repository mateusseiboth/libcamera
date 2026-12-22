/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Copyright (C) 2021, Google inc.
 *
 * IPU3 Black Level Correction control
 */

#include "blc.h"

#include <libcamera/base/log.h>

/**
 * \file blc.h
 * \brief IPU3 Black Level Correction control
 */

namespace libcamera {

namespace ipa::ipu3::algorithms {

LOG_DEFINE_CATEGORY(IPU3Blc)

/**
 * \class BlackLevelCorrection
 * \brief A class to handle black level correction
 *
 * The pixels output by the camera normally include a black level, because
 * sensors do not always report a signal level of '0' for black. Pixels at or
 * below this level should be considered black. To achieve that, the ImgU BLC
 * algorithm subtracts a configurable offset from all pixels.
 *
 * The black level can be measured at runtime from an optical dark region of the
 * camera sensor, or measured during the camera tuning process. The first option
 * isn't currently supported.
 */

BlackLevelCorrection::BlackLevelCorrection()
{
}

/*
 * The ImgU subtracts the same value from every colour channel. A sensor that
 * removes its own black level (the GC5024) must not lose another 64 off the
 * red and blue channels, which tints shadows and AWB green.
 */
static uint16_t readBlackLevel(const IPAContext &context)
{
	static constexpr uint16_t kDefaultBlackLevel = 64;
	static constexpr unsigned int kHelperToImgUShift = 6;

	if (!context.camHelper || !context.camHelper->blackLevel())
		return kDefaultBlackLevel;

	return *context.camHelper->blackLevel() >> kHelperToImgUShift;
}

/**
 * \brief Fill in the parameter structure, and enable black level correction
 * \param[in] context The shared IPA context
 * \param[in] frame The frame context sequence number
 * \param[in] frameContext The FrameContext for this frame
 * \param[out] params The IPU3 parameters
 *
 * Populate the IPU3 parameter structure with the correction values for each
 * channel and enable the corresponding ImgU block processing.
 */
void BlackLevelCorrection::prepare(IPAContext &context,
				   const uint32_t frame,
				   [[maybe_unused]] IPAFrameContext &frameContext,
				   ipu3_uapi_params *params)
{
	/*
	 * The Optical Black Level correction values: the sensor helper's black
	 * level when it has one (the sensor's own, 16 bits, taken down to the
	 * 10 bits of the ImgU input), else the first rough approximation.
	 * \todo The correction values should come from sensor specific
	 * tuning processes.
	 */
	const uint16_t level = readBlackLevel(context);
	/* Once per stream, with the white balance's lines (#466). */
	if (frame == 0)
		LOG(IPU3Blc, Info) << "black level " << level << " of 1023";

	params->obgrid_param.gr = level;
	params->obgrid_param.r = level;
	params->obgrid_param.b = level;
	params->obgrid_param.gb = level;

	/* Enable the custom black level correction processing */
	params->use.obgrid = 1;
	params->use.obgrid_param = 1;
}

REGISTER_IPA_ALGORITHM(BlackLevelCorrection, "BlackLevelCorrection")

} /* namespace ipa::ipu3::algorithms */

} /* namespace libcamera */
