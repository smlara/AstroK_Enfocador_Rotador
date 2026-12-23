#include "ExternalDisplay.h"
#include "Config.h"

// Copiada del enfocador y rotador, sin WiFi ni avisos fijos.

ExternalDisplay::ExternalDisplay()
    : display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET), _enabled(false),
      _encendida(true), _encendidaHasta(0), _hayEnviado(false) {}

void ExternalDisplay::begin()
{
    // Intentamos inicializar. Si no responde en la dirección 0x3C, begin() devuelve false.
    if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C))
    {
        // OLED no encontrado. Continuando sin pantalla...
        _enabled = false;
        fijarLed(); // la busqueda de la direccion ya ha pasado por SDA
        return;
    }

    _enabled = true;
    display.setRotation(OLED_ROTATION); // Pantalla montada al reves
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    volcar();
    _encendidaHasta = millis() + OLED_ENCENDIDA_INICIO_MS;
}

void ExternalDisplay::encender(bool on)
{
    if (on == _encendida) return; // cada comando es una transaccion I2C
    display.ssd1306_command(on ? SSD1306_DISPLAYON : SSD1306_DISPLAYOFF);
    _encendida = on;
    fijarLed();
}

void ExternalDisplay::volcar()
{
    // Sin cambios no se manda nada: ahorra los ~25 ms de I2C y, en las placas
    // con WS2812 en SDA, el destello blanco que cada volcado le provoca.
    // DISPLAYOFF conserva la RAM de la pantalla, asi que lo enviado sigue
    // valiendo al volver a encenderla.
    uint8_t *buf = display.getBuffer();
    if (_hayEnviado && memcmp(buf, _enviado, sizeof(_enviado)) == 0)
        return;
    display.display();
    memcpy(_enviado, buf, sizeof(_enviado));
    _hayEnviado = true;
    fijarLed();
}

void ExternalDisplay::fijarLed()
{
#ifdef PIN_LED_RGB
    // Ver PIN_LED_RGB en Config.h. El RMT toma el pin, manda los 24 bits
    // (G, R, B, el mas alto primero, a 100 ns por tick) y deja la linea baja
    // mas de 280 us, que es lo que hace al WS2812 quedarse con el color.
    // Luego el pin vuelve al I2C: Wire.begin() no lo reconecta si el bus ya
    // esta iniciado, de ahi el end().
    rmt_obj_t *rmt = rmtInit(PIN_LED_RGB, RMT_TX_MODE, RMT_MEM_64);
    if (rmt) {
        rmtSetTick(rmt, 100);
        rmt_data_t bits[24];
        for (int i = 0; i < 24; i++) {
            bool uno = LED_RGB_BRILLO & (0x80 >> (i % 8));
            bits[i].level0 = 1;
            bits[i].duration0 = uno ? 8 : 4;
            bits[i].level1 = 0;
            bits[i].duration1 = uno ? 4 : 8;
        }
        rmtWriteBlocking(rmt, bits, 24);
        delayMicroseconds(300);
        rmtDeinit(rmt);
    }
    Wire.end();
    Wire.begin(PIN_SDA, PIN_SCL);
#endif
}

void ExternalDisplay::despertar()
{
    if (!_enabled)
        return;
    unsigned long hasta = millis() + OLED_ENCENDIDA_MOVIMIENTO_MS;
    if ((long)(hasta - _encendidaHasta) > 0) _encendidaHasta = hasta;
    encender(true);
}

void ExternalDisplay::actualizar(const char *grande, const char *pequeno, bool activo)
{
    if (!_enabled)
        return;
    if (activo) despertar();
    if ((long)(millis() - _encendidaHasta) >= 0) encender(false);
    // Apagada no se redibuja: se ahorran los ~25 ms de I2C de display()
    if (!_encendida) return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print(F("AstroK WHEEL v" FW_VERSION));

    display.setTextSize(2);
    display.setCursor(0, ZONA_INFERIOR_Y);
    display.print(grande);

    if (pequeno[0]) {
        int16_t bx, by;
        uint16_t bw, bh;
        display.setTextSize(1);
        display.getTextBounds(pequeno, 0, 0, &bx, &by, &bw, &bh);
        display.setCursor(SCREEN_WIDTH - bw, ZONA_INFERIOR_Y + (16 - 8) / 2);
        display.print(pequeno);
    }
    volcar();
}
