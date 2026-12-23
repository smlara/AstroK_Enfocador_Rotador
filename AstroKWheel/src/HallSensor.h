#ifndef HALL_SENSOR_H
#define HALL_SENSOR_H

#include <Arduino.h>

// SS49E: sensor Hall lineal, a 3,3 V. Se lee cada milisegundo y se suaviza.
// El retraso del filtro son ~4 ms, unos 5 pasos a velocidad de barrido.
class HallSensor {
public:
    explicit HallSensor(uint8_t pin);
    void begin();
    // true si hay lectura nueva.
    bool leer();
    int mv() const { return (int)(_filtrado + 0.5f); }

private:
    uint8_t _pin;
    float _filtrado;
    unsigned long _ultimaUs;
};

#endif
