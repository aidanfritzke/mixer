/*
 * Flash sector erase and word programming for the settings sector.
 */
#ifndef FLASH_H
#define FLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SETTINGS_FLASH_ADDR   0x08060000u
#define SETTINGS_FLASH_SECTOR 7u

/* Erases the sector and programs len bytes (a multiple of 4) from data.
 * Stalls the CPU for up to a few seconds; extends the watchdog meanwhile. */
bool flash_write_sector(uint32_t sector, uint32_t addr, const void *data, size_t len);

#endif /* FLASH_H */
