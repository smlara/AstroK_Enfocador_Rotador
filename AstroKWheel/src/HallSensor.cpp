#include "HallSensor.h"

#define HALL_PERIODO_US 1000UL

HallSensor::HallSensor(uint8_t pin) : _pin(pin), _filtrado(0), _ultimaUs(0) {}

void HallSensor::begin() {
    // Sin pull-up ni pull-down: cargarian la salida del sensor.
    pinMode(_pin, INPUT);
    // 11 dB: el rango util del C3 llega a ~2,5 V. Con 1,65 V en reposo quedan
    // unos 850 mV por arriba; si el iman pide mas, el pico sale plano.
    analogSetPinAttenuation(_pin, ADC_11db);

    long suma = 0;
    for (int i = 0; i < 16; i++) suma += analogReadMilliVolts(_pin);
    _filtrado = suma / 16.0f;
    _ultimaUs = micros();
}

bool HallSensor::leer() {
    unsigned long ahora = micros();
    if (ahora - _ultimaUs < HALL_PERIODO_US) return false;
    _ultimaUs = ahora;
    _filtrado += ((float)analogReadMilliVolts(_pin) - _filtrado) / 4.0f;
    return true;
}
