// Configuração da tela ILI9341 (SPI) para a LovyanGFX.
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "config.h"

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9341 _painel;
  lgfx::Bus_SPI _barramento;
  lgfx::Light_PWM _luz;

 public:
  LGFX() {
    {
      auto cfg = _barramento.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = 40000000;   // se aparecer lixo na imagem, baixe para 27000000
      cfg.freq_read = 16000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = PINO_SCK;
      cfg.pin_mosi = PINO_MOSI;
      cfg.pin_miso = PINO_MISO;
      cfg.pin_dc = PINO_DC;
      _barramento.config(cfg);
      _painel.setBus(&_barramento);
    }
    {
      auto cfg = _painel.config();
      cfg.pin_cs = PINO_CS;
      cfg.pin_rst = PINO_RST;
      cfg.pin_busy = -1;
      cfg.panel_width = 240;
      cfg.panel_height = 320;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable = true;
      cfg.invert = false;      // cores em negativo? troque para true
      cfg.rgb_order = false;   // vermelho e azul trocados? troque para true
      cfg.dlen_16bit = false;
      cfg.bus_shared = false;
      _painel.config(cfg);
    }
    {
      auto cfg = _luz.config();
      cfg.pin_bl = PINO_LUZ;
      cfg.invert = false;
      cfg.freq = 44100;
      cfg.pwm_channel = 7;
      _luz.config(cfg);
      _painel.setLight(&_luz);
    }
    setPanel(&_painel);
  }
};
