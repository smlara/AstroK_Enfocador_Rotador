#ifndef MANUAL_ENCODER_H
#define MANUAL_ENCODER_H

#include <Arduino.h>

// KY-040: girar elige y pulsar confirma. Lectura por sondeo, como en el
// enfocador y rotador. Aqui no se decide nada: main.cpp reparte las acciones.
class ManualEncoder {
public:
    ManualEncoder(uint8_t clkPin, uint8_t dtPin, uint8_t swPin);
    void begin();
    // Llamar en cada vuelta del bucle.
    void leer();

    // Cada una devuelve lo ocurrido desde la ultima llamada, y lo borra.
    int checkGiro();        // clics, con signo
    bool checkPulsacion();  // corta, al soltar
    bool checkLarga();      // 3 s, sin esperar a soltar

private:
    uint8_t _clk, _dt, _sw;
    int _lastClkState;
    int _giro;
    bool _pulsacion;
    bool _larga;
    bool _isPressed;
    bool _actionTaken;
    unsigned long _buttonPressStartTime;
    unsigned long _lastButtonChangeTime;
};

#endif
