/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Second names for hardware registers and for registers with a fixed purpose, which say what they
 * are for. They are the same as those in Ports.h and Registers.h, which have the names of the
 * manual and describe them: programs can use either. */

#pragma once

#include "Dsp/Ports.h"
#include "Dsp/Registers.h"

#ifdef __cplusplus
extern "C" {
#endif

/* DMA between main memory and the DSP. Writing the length starts it. */
extern volatile uint16_t gDmaControl DSP_PORT("DSCR");
extern volatile uint16_t gDmaLength DSP_PORT("DSBL");
extern volatile uint16_t gDmaDspAddress DSP_PORT("DSPA");
extern volatile uint16_t gDmaMainMemoryHigh DSP_PORT("DSMAH");
extern volatile uint16_t gDmaMainMemoryLow DSP_PORT("DSMAL");

/* Accelerator, which reads and writes audio memory. */
extern volatile uint16_t gAcceleratorFormat DSP_PORT("FORMAT");
extern volatile uint16_t gAcceleratorRawData DSP_PORT("ACDRAW");
extern volatile uint16_t gAcceleratorStartHigh DSP_PORT("ACSAH");
extern volatile uint16_t gAcceleratorStartLow DSP_PORT("ACSAL");
extern volatile uint16_t gAcceleratorEndHigh DSP_PORT("ACEAH");
extern volatile uint16_t gAcceleratorEndLow DSP_PORT("ACEAL");
extern volatile uint16_t gAcceleratorCurrentHigh DSP_PORT("ACCAH");
extern volatile uint16_t gAcceleratorCurrentLow DSP_PORT("ACCAL");
extern volatile uint16_t gAcceleratorSample DSP_PORT("ACDSAMP");
extern volatile uint16_t gAcceleratorGain DSP_PORT("GAIN");
extern volatile uint16_t gAcceleratorInput DSP_PORT("ACIN");
extern volatile uint16_t gAdpcmPredictorScale DSP_PORT("PRED_SCALE");
extern volatile uint16_t gAdpcmLastSample DSP_PORT("YN1");
extern volatile uint16_t gAdpcmSampleBefore DSP_PORT("YN2");
extern volatile uint16_t gAudioMemoryDmaMask DSP_PORT("AMDM");

/* Mail. */
extern volatile uint16_t gInterruptCpu DSP_PORT("DIRQ");
extern volatile uint16_t gMailToCpuHigh DSP_PORT("DMBH");
extern volatile uint16_t gMailToCpuLow DSP_PORT("DMBL");
extern volatile uint16_t gMailFromCpuHigh DSP_PORT("CMBH");
extern volatile uint16_t gMailFromCpuLow DSP_PORT("CMBL");

/* The page of short addresses. Has to be DSP_HARDWARE_PAGE. */
extern volatile uint16_t rShortAddressPage DSP_REG("CR");

/* Lengths of the circular buffers of AR0 to AR3, less 1, or DSP_NO_WRAP. */
extern volatile uint16_t rWrap0 DSP_REG("WR0");
extern volatile uint16_t rWrap1 DSP_REG("WR1");
extern volatile uint16_t rWrap2 DSP_REG("WR2");
extern volatile uint16_t rWrap3 DSP_REG("WR3");

#ifdef __cplusplus
}
#endif
