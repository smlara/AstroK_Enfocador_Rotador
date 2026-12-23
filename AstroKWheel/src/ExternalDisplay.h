#ifndef EXTERNAL_DISPLAY_H
#define EXTERNAL_DISPLAY_H

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

// OLED 0.91" 128x32
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET -1
// 0 = normal, 2 = girada 180 grados. Depende de como quede en la caja.
#define OLED_ROTATION 2
#define ZONA_INFERIOR_Y 14

// Se apaga sola: da luz junto a la camara.
#define OLED_ENCENDIDA_INICIO_MS 60000UL
#define OLED_ENCENDIDA_MOVIMIENTO_MS 10000UL

class ExternalDisplay {
public:
    ExternalDisplay();
    void begin();
    // Texto grande y, a la derecha, otro pequeno (puede ir vacio).
    // `activo` mantiene la pantalla encendida.
    void actualizar(const char *grande, const char *pequeno, bool activo);
    // Interaccion del usuario o movimiento nuevo: enciende la pantalla.
    void despertar();

private:
    Adafruit_SSD1306 display;
    bool _enabled;
    bool _encendida;
    unsigned long _encendidaHasta;

    // Lo ultimo enviado al OLED, para no repetir un volcado identico.
    uint8_t _enviado[SCREEN_WIDTH * ((SCREEN_HEIGHT + 7) / 8)];
    bool _hayEnviado;

    void encender(bool on);
    void volcar();
    void fijarLed();
};

#endif
