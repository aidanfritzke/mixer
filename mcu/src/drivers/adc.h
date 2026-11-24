/*
 * Control scan: TIM2 triggers a 10-channel ADC1 scan at 32 kHz, and DMA2
 * stores 16 scans per block in a double buffer. Each block yields one
 * 16-sample sum per direct control (2,000 readings per second) and one per
 * multiplexed control (250 per second). The interrupt advances the
 * 74HC4051 at each block boundary and drops the first multiplexed sample
 * after a select change.
 */
#ifndef ADC_H
#define ADC_H

#include <stdbool.h>
#include <stdint.h>

#include "ctl_ids.h"

void adc_init(void);

/* Copies the latest readings (16-bit sums, 0 to 65520). */
void adc_readings(uint16_t out[CTL_COUNT]);

/* Blocks completed since start; all controls are valid after 9. */
uint32_t adc_blocks(void);

/* Recovers from an ADC overrun or DMA error. Call once per tick. Returns
 * true if a restart happened. */
bool adc_service(void);

uint32_t adc_restarts(void);

#endif /* ADC_H */
