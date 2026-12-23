#ifndef TMC2226_MANAGER_H
#define TMC2226_MANAGER_H

#include <Arduino.h>
#include <TMCStepper.h>
#include "Config.h"

// La del enfocador y rotador, sin StallGuard: con la corriente de este motor
// no da lectura util, y aqui un atasco se nota porque no llega el iman.
class TMC2226Manager {
public:
    TMC2226Manager();
    void begin(uint16_t current_ma, uint16_t microsteps, uint16_t hold_current_ma);
    // Banderas de DRV_STATUS en texto. OLA/OLB a 1 no son averia con este
    // motor: la bobina limita la corriente antes que el driver.
    String getDiagnostics();

private:
    // TMC2209Stepper sirve tambien para el TMC2226: mismo mapa de registros.
    TMC2209Stepper driver;
};

#endif
