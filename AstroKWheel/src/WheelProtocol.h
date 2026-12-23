#ifndef WHEEL_PROTOCOL_H
#define WHEEL_PROTOCOL_H

#include <Arduino.h>
#include <PosicionRueda.h>
#include "TMC2226Manager.h"

/*
 * === PROTOCOLO SERIE ASTROKWHEEL ===
 * :[COMANDO][PARAMETROS]#  por USB a 115200, con el mismo marcado que el
 * enfocador y rotador.
 *
 * :DM#        -> Equipo: "WHEEL#"
 * :DV#        -> Version del firmware
 * :GP#        -> Filtro centrado ahora: "1#" a "5#", o "0#" si no hay
 *                (moviendose, parado a medias o en error)
 * :GN#        -> Filtro pedido
 * :GI#        -> "01#" si se mueve, "00#" si no
 * :GE#        -> "OK#" o "ER:SIN_IMAN#", "ER:SIN_REFERENCIA#",
 *                "ER:NO_CENTRA#", "ER:SENSOR#"
 * :SN<1-5>#   -> Ir a ese filtro. "OK#" o "ER:PARAMS#"
 * :PH#        -> Buscar el iman del filtro 1. "OK#"
 * :FQ#        -> Parar. "OK#"
 *
 * Para calibrar:
 * :DW#        -> Sensor y rueda: mV ahora, pico y ancho del ultimo iman, pasos
 *                medidos entre imanes (ENTRE) y veces que hubo que corregir
 * :DS#        -> Banderas del TMC2226
 * :JM<pasos># -> Mueve el motor esos micropasos (con signo), sin mirar los
 *                imanes. Sirve sin sensor, para probar si el rodillo arrastra.
 *                Se olvida la posicion. "OK#" o "ER:PARAMS#"
 * :TM1# :TM0# -> Empieza o deja de enviar "pasos,mV" cada 20 ms, para ver la
 *                senal de los imanes en una grafica
 */
class WheelProtocol {
public:
    WheelProtocol(PosicionRueda &rueda, TMC2226Manager &tmc);
    void procesarSerial(long pasos);
    void telemetria(long pasos, int mv);

private:
    PosicionRueda &_rueda;
    TMC2226Manager &_tmc;
    String _buffer;
    bool _telemetria;
    unsigned long _ultimaTelemetria;

    void ejecutarComando(const String &cmd, long pasos);
};

#endif
