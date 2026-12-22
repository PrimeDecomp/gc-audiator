/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The hardware registers of the DSP, by the names in Duddie's GameCube DSP User's Manual. */

#pragma once

#include "Dsp/Version.h"

#include <stdint.h>

/* Lets a variable of a function stand for a port, by its name in the manual or its address:
 *
 *   uint16_t length DSP_PORT("DSBL") = gLength; */
#define DSP_PORT(name) __attribute__((dsp_port(name)))

#ifdef __cplusplus
extern "C" {
#endif

/* DMA between main memory and the DSP. Writing the length starts it. */
extern volatile uint16_t gDSCR DSP_PORT("DSCR");   /* control, see DspDmaControl */
extern volatile uint16_t gDSBL DSP_PORT("DSBL");   /* length in bytes */
extern volatile uint16_t gDSPA DSP_PORT("DSPA");   /* address in the DSP, in words */
extern volatile uint16_t gDSMAH DSP_PORT("DSMAH"); /* address in main memory */
extern volatile uint16_t gDSMAL DSP_PORT("DSMAL");

/* Accelerator, which reads and writes audio memory. */
extern volatile uint16_t gFORMAT DSP_PORT("FORMAT"); /* sample format */
extern volatile uint16_t gACDRAW DSP_PORT("ACDRAW"); /* raw data */
extern volatile uint16_t gACSAH DSP_PORT("ACSAH");   /* start address */
extern volatile uint16_t gACSAL DSP_PORT("ACSAL");
extern volatile uint16_t gACEAH DSP_PORT("ACEAH"); /* end address */
extern volatile uint16_t gACEAL DSP_PORT("ACEAL");
extern volatile uint16_t gACCAH DSP_PORT("ACCAH"); /* current address */
extern volatile uint16_t gACCAL DSP_PORT("ACCAL");
extern volatile uint16_t gPRED_SCALE DSP_PORT("PRED_SCALE"); /* ADPCM predictor and scale */
extern volatile uint16_t gYN1 DSP_PORT("YN1");               /* last sample */
extern volatile uint16_t gYN2 DSP_PORT("YN2");               /* the one before */
extern volatile uint16_t gACDSAMP DSP_PORT("ACDSAMP");       /* decoded samples */
extern volatile uint16_t gGAIN DSP_PORT("GAIN");
extern volatile uint16_t gACIN DSP_PORT("ACIN");
extern volatile uint16_t gAMDM DSP_PORT("AMDM"); /* 1 masks DMA with audio memory */

/* Mail. Bit 15 of the high half is set while a mail waits to be read. */
extern volatile uint16_t gDIRQ DSP_PORT("DIRQ"); /* 1 interrupts the CPU */
extern volatile uint16_t gDMBH DSP_PORT("DMBH"); /* to the CPU */
extern volatile uint16_t gDMBL DSP_PORT("DMBL");
extern volatile uint16_t gCMBH DSP_PORT("CMBH"); /* from the CPU */
extern volatile uint16_t gCMBL DSP_PORT("CMBL"); /* reading this takes the mail */

/* Set in the high half of a mail until the other side has read it. */
#define DSP_MAIL_WAITING 0x8000

/* The bits that count in the high half of an address in main memory. */
#define DSP_MAIN_MEMORY_MASK 0x0fff

/* Filter coefficients of the ADPCM decoder: pairs for eight predictors. */
#define DSP_COEFFICIENT_COUNT 16
extern volatile int16_t gCoefficients[DSP_COEFFICIENT_COUNT] DSP_PORT("COEF");

/* The address of gACDSAMP for address registers. That of a variable does not work there, because
 * the DSP extends the short addresses of ports. */
#define DSP_SAMPLE_ADDRESS 0xffdd

typedef enum {
  DSP_TO_DATA = 0,      /* main memory to data memory */
  DSP_FROM_DATA = 1,    /* data memory to main memory */
  DSP_TO_PROGRAM = 2,   /* main memory to program memory */
  DSP_FROM_PROGRAM = 3, /* program memory to main memory */
  DSP_BUSY = 4,         /* set by the hardware during a transfer */
} DspDmaControl;

/* The ROM in data memory, which has coefficients for resampling and a sine. */
#define DSP_COEFFICIENT_ROM 0x1000
#define DSP_COEFFICIENT_ROM_WORDS 0x800
extern const volatile uint16_t
    gCoefficientRom[DSP_COEFFICIENT_ROM_WORDS] DSP_PORT(DSP_COEFFICIENT_ROM);

/* The size of data memory, which starts at address 0. */
#define DSP_DATA_WORDS 0x1000

#ifdef __cplusplus
}
#endif
