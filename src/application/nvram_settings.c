/**
 * @file nvram_settings.c
 * @brief Device settings stored in NVRAM (see hal nvram).
 */

#include "config.h"

#include <stdbool.h>

#include "backlight.h"
#include "nvram/nvram.h"
#include "tube.h"
#include "utils/assert.h"

#include "nvram_settings.h"

// The layout is stored in flash: change it only together with NVRAM_SETTINGS_VERSION
_Static_assert(sizeof(nvram_settings_t) == 2, "nvram_settings_t layout changed");

const nvram_settings_t nvram_settings_default = {
    .backlight_effect_idx = BACKLIGHT_EFFECT_IDX__DEFAULT,
    .tube_dot_mode = TUBE_DOT_MODE__DEFAULT,
};

nvram_t nvram_settings;

error_t nvram_settings_init(void)
{
  hal_assert(sizeof(nvram_settings_t) <= NVRAM_USER_SIZE);

  nvram_init_struct_t init_struct = {0};
  error_t res = nvram_struct_init(&init_struct, NVRAM_DRIVER__INT_FLASH);
  hal_assert(res == ERR_OK);
  if (res != ERR_OK)
  {
    return res;
  }

  init_struct.version = NVRAM_SETTINGS_VERSION;
  if (nvram_init(&nvram_settings, &init_struct) != ERR_OK)
  {
    nvram_settings_set_default();
  }

  return ERR_OK;
}

void nvram_settings_process(void)
{
  nvram_process(&nvram_settings);
}

void nvram_settings_set_default(void)
{
  nvram_write_default_struct(&nvram_settings, (uint8_t *)&nvram_settings_default,
                             sizeof(nvram_settings_t));
}
