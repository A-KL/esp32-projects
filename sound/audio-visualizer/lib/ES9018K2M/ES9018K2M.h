#pragma once

struct es9018_handle_t {
  const uint8_t chip_id = 0x00;
  uint8_t address = 0x48;
  uint8_t general_settings = 0x80;
  uint8_t volume_left = 0x00;
  uint8_t volume_right = 0x00;
  uint8_t input_config = 0x8C;

  uint8_t bps() const {
    switch (input_config & 0xC0) {
        case 0x00: return 16;
        case 0x80: return 32;
        case 0x40: return 24;
        default:   return 0;
      }
  };
  // void bps(uint8_t bps) const {

  // }
};

bool ES9018K2M_init(es9018_handle_t& handle);

bool ES9018K2M_set_mute(es9018_handle_t& handle, const bool mute);

bool ES9018K2M_set_volume(es9018_handle_t& handle, const uint8_t volume);

uint8_t ES9018K2M_get_volume(es9018_handle_t& handle);

