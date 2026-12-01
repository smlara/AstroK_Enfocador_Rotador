#include "ExternalDisplay.h"
#include "Config.h"

ExternalDisplay::ExternalDisplay()
    : display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET), _enabled(false),
      _encendida(true), _fijo(false), _tamMensaje(1), _encendidaHasta(0), _hayEnviado(false) {}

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

void ExternalDisplay::mantenerEncendida(unsigned long ms)
{
    unsigned long hasta = millis() + ms;
    if ((long)(hasta - _encendidaHasta) > 0) _encendidaHasta = hasta;
    encender(true);
}

void ExternalDisplay::despertar()
{
    if (!_enabled)
        return;
    _fijo = false;
    mantenerEncendida(OLED_ENCENDIDA_MOVIMIENTO_MS);
}

void ExternalDisplay::dibujarCabecera()
{
    // Franja superior (0-7px): versión de firmware normalmente, o la IP
    // cuando hay conexión WiFi en modo STA (en AP se sigue viendo la
    // versión, ya que el nombre/IP del AP se muestran aparte al arrancar).
    display.setTextSize(1);
    display.setCursor(0, 0);
    if (WiFi.getMode() == WIFI_STA && WiFi.status() == WL_CONNECTED) {
        display.print(F("IP: "));
        display.print(WiFi.localIP().toString());
    } else {
        if (isRotator) {
            display.print(F("AstroK ROTATOR v"));
        } else {
            display.print(F("AstroK FOCUSER v"));
        }
#ifdef FW_VERSION
        display.print(F(FW_VERSION));
#endif
    }
}

void ExternalDisplay::actualizar(long posActual, long posTarget, int multiplicador, bool moviendo)
{
    if (!_enabled)
        return;

    if (moviendo) mantenerEncendida(OLED_ENCENDIDA_MOVIMIENTO_MS);
    if ((long)(millis() - _encendidaHasta) >= 0) encender(false);
    // Apagada no se redibuja: se ahorran los ~25 ms de I2C de display()
    if (!_encendida) return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    dibujarCabecera();

    // Valor principal (franja central). Se deja un margen de 2px respecto a
    // la cabecera (ZONA_INFERIOR_Y en vez de justo a continuación) para que
    // no queden pegadas visualmente.
    display.setCursor(0, ZONA_INFERIOR_Y);
    if (isRotator) {
        // Restamos el offset central antes de calcular los grados
        float grados = (float)(posActual - POSICION_CENTRAL) / PASOS_POR_GRADO;

        // Normalizar 0-360
        while (grados >= 360.0)
            grados -= 360.0;
        while (grados < 0.0)
            grados += 360.0;

        // Evitar mostrar 360.0 por redondeo al imprimir con 1 decimal
        if (grados >= 359.95) grados = 0.0;

        display.setTextSize(2);
        display.print(grados, 1);
    } else {
        display.setTextSize(2);
        display.print(posActual);
    }

    // Multiplicador: mismo renglón que el valor principal, pegado al borde
    // derecho (no a continuación del número, para no solaparse con él).
    String multTxt;
    switch (multiplicador) { // multiplicador aquí recibe el estado casteado a int
        case 0: multTxt = F("x0.1 deg"); break;   // MULT_0_1
        case 1: multTxt = F("x1 deg"); break;     // MULT_1
        case 2: multTxt = F("x10 steps"); break;  // MULT_10_STEP
        case 3: multTxt = F("x100 steps"); break; // MULT_100_STEP
        case 4: multTxt = F("x500 steps"); break;  // MULT_500_STEP
        default: multTxt = F("ERR"); break;
    }
    // Con 6 cifras (el enfocador llega a 999999) el numero ocupa 72 px y
    // "x500 steps" otros 60: no caben juntos en 128. Se quita la unidad.
    if (!isRotator && labs(posActual) >= 100000) multTxt.replace(" steps", "");
    display.setTextSize(1);
    int16_t bx, by;
    uint16_t bw, bh;
    display.getTextBounds(multTxt, 0, 0, &bx, &by, &bw, &bh);
    // Centrado verticalmente respecto a la altura del valor grande (tamaño 2,
    // 16px), no pegado a su borde superior.
    int multY = ZONA_INFERIOR_Y + (16 - 8) / 2;
    display.setCursor(SCREEN_WIDTH - bw, multY);
    display.print(multTxt);

    volcar();
}

void ExternalDisplay::mostrarMensaje(String msg, uint8_t size, bool fijo)
{
    if (!_enabled)
        return;
    _mensaje = msg;
    _tamMensaje = size;
    if (fijo) _fijo = true;
    // Se enciende aunque el motor este parado, para que se vea. Mientras sea
    // fijo, actualizar() no la apaga.
    mantenerEncendida(OLED_ENCENDIDA_MOVIMIENTO_MS);
    refrescarMensaje();
}

void ExternalDisplay::refrescarMensaje()
{
    if (!_enabled)
        return;
    String msg = _mensaje;
    uint8_t size = _tamMensaje;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    dibujarCabecera();

    // El mensaje se centra solo en la franja inferior (debajo de la
    // cabecera), que sigue visible con la versión/IP mientras dura el mensaje.
    display.setTextSize(size);
    int zonaInferior = SCREEN_HEIGHT - ZONA_INFERIOR_Y;
    int y = ZONA_INFERIOR_Y + (zonaInferior - (8 * size)) / 2;
    if (y < ZONA_INFERIOR_Y) y = ZONA_INFERIOR_Y;
    display.setCursor(0, y);
    display.println(msg);
    volcar();
}

void ExternalDisplay::mostrarProgreso(int porcentaje, bool web)
{
    if (!_enabled)
        return;
    if (porcentaje < 0) porcentaje = 0;
    if (porcentaje > 100) porcentaje = 100;
    mantenerEncendida(OLED_ENCENDIDA_MOVIMIENTO_MS);

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print(web ? F("UPDATING WEB...") : F("UPDATING..."));

    String pct = String(porcentaje) + "%";
    int16_t bx, by;
    uint16_t bw, bh;
    display.getTextBounds(pct, 0, 0, &bx, &by, &bw, &bh);
    display.setCursor(SCREEN_WIDTH - bw, 0);
    display.print(pct);

    // Barra en la franja inferior: marco y relleno proporcional.
    const int alto = SCREEN_HEIGHT - ZONA_INFERIOR_Y;
    display.drawRect(0, ZONA_INFERIOR_Y, SCREEN_WIDTH, alto, SSD1306_WHITE);
    int relleno = (SCREEN_WIDTH - 4) * porcentaje / 100;
    if (relleno > 0)
        display.fillRect(2, ZONA_INFERIOR_Y + 2, relleno, alto - 4, SSD1306_WHITE);
    volcar();
}

void ExternalDisplay::mostrarConexionWiFi(String status, String info) {
    if (!_enabled) return;
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);

    // Sin cabecera ni línea separadora: en el OLED de 0.91" (32px) solo caben
    // dos líneas de texto, así que usamos la primera y la última.
    display.setCursor(0, 0);
    display.println(status);

    display.setCursor(0, SCREEN_HEIGHT - 8);
    display.println(info);

    volcar();
}