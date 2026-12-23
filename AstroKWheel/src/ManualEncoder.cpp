#include "ManualEncoder.h"

#define BOTON_ANTIRREBOTE_MS 50
#define BOTON_LARGA_MS 3000

ManualEncoder::ManualEncoder(uint8_t clkPin, uint8_t dtPin, uint8_t swPin)
    : _clk(clkPin), _dt(dtPin), _sw(swPin), _lastClkState(HIGH), _giro(0),
      _pulsacion(false), _larga(false), _isPressed(false), _actionTaken(false),
      _buttonPressStartTime(0), _lastButtonChangeTime(0)
{
}

void ManualEncoder::begin() {
    pinMode(_clk, INPUT_PULLUP);
    pinMode(_dt, INPUT_PULLUP);
    pinMode(_sw, INPUT_PULLUP);
    _lastClkState = digitalRead(_clk);
}

void ManualEncoder::leer() {
    unsigned long ahora = millis();
    bool pulsado = digitalRead(_sw) == LOW;

    if (pulsado && !_isPressed) {
        if (ahora - _lastButtonChangeTime > BOTON_ANTIRREBOTE_MS) {
            _isPressed = true;
            _actionTaken = false;
            _buttonPressStartTime = ahora;
        }
    } else if (pulsado && !_actionTaken) {
        if (ahora - _buttonPressStartTime > BOTON_LARGA_MS) {
            _actionTaken = true;
            _larga = true;
        }
    } else if (!pulsado && _isPressed) {
        _isPressed = false;
        _lastButtonChangeTime = ahora;
        if (!_actionTaken && ahora - _buttonPressStartTime > BOTON_ANTIRREBOTE_MS)
            _pulsacion = true;
    }

    // Un clic por flanco de bajada de CLK; DT da el sentido, invertido como en
    // el enfocador y rotador para que coincida con el giro fisico.
    int clkState = digitalRead(_clk);
    if (clkState != _lastClkState && clkState == LOW)
        _giro += (digitalRead(_dt) != clkState) ? -1 : 1;
    _lastClkState = clkState;
}

int ManualEncoder::checkGiro() {
    int g = _giro;
    _giro = 0;
    return g;
}

bool ManualEncoder::checkPulsacion() {
    bool p = _pulsacion;
    _pulsacion = false;
    return p;
}

bool ManualEncoder::checkLarga() {
    bool l = _larga;
    _larga = false;
    return l;
}
