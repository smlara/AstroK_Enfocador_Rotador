#include "WheelProtocol.h"

// Un comando valido no pasa de una docena de letras.
#define MAX_COMANDO 24
#define TELEMETRIA_MS 20

WheelProtocol::WheelProtocol(PosicionRueda &rueda, TMC2226Manager &tmc)
    : _rueda(rueda), _tmc(tmc), _telemetria(false), _ultimaTelemetria(0) {
    _buffer.reserve(MAX_COMANDO);
}

void WheelProtocol::procesarSerial(long pasos) {
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        if (c == ':') {
            _buffer = "";
        } else if (c == '#') {
            ejecutarComando(_buffer, pasos);
            _buffer = "";
        } else if (_buffer.length() < MAX_COMANDO) {
            _buffer += c;
        }
    }
}

void WheelProtocol::telemetria(long pasos, int mv) {
    if (!_telemetria || millis() - _ultimaTelemetria < TELEMETRIA_MS) return;
    _ultimaTelemetria = millis();
    Serial.printf("%ld,%d\n", pasos, mv);
}

static const char *textoError(ErrorRueda e) {
    switch (e) {
        case ERROR_NINGUNO:        return "OK#";
        case ERROR_SIN_IMAN:       return "ER:SIN_IMAN#";
        case ERROR_SIN_REFERENCIA: return "ER:SIN_REFERENCIA#";
        case ERROR_NO_CENTRA:      return "ER:NO_CENTRA#";
        case ERROR_SENSOR:         return "ER:SENSOR#";
    }
    return "ER#";
}

void WheelProtocol::ejecutarComando(const String &cmd, long pasos) {
    if (cmd.length() < 2) return;
    String codigo = cmd.substring(0, 2);
    codigo.toUpperCase();
    String params = cmd.substring(2);

    if (codigo == "DM") Serial.print("WHEEL#");
    else if (codigo == "DV") Serial.print(FW_VERSION "#");
    else if (codigo == "GP") Serial.printf("%d#", _rueda.filtroActual());
    else if (codigo == "GN") Serial.printf("%d#", _rueda.filtroPedido());
    else if (codigo == "GI") Serial.print(_rueda.enMovimiento() ? "01#" : "00#");
    else if (codigo == "GE") Serial.print(textoError(_rueda.error()));
    else if (codigo == "SN") {
        bool ok = params.length() == 1 && _rueda.irA(params[0] - '0', pasos);
        Serial.print(ok ? "OK#" : "ER:PARAMS#");
    }
    else if (codigo == "PH") { _rueda.buscarReferencia(pasos); Serial.print("OK#"); }
    else if (codigo == "FQ") { _rueda.parar(); Serial.print("OK#"); }
    else if (codigo == "DW") {
        Serial.printf("MV=%d PICO=%d ANCHO=%ld ENTRE=%ld CORR=%d POS=%ld#",
                      _rueda.desvioMv() + HALL_REPOSO_MV, _rueda.picoMv(), _rueda.anchoIman(),
                      _rueda.pasosEntreImanes(), _rueda.correcciones(), pasos);
    }
    else if (codigo == "DS") { Serial.print(_tmc.getDiagnostics()); Serial.print("#"); }
    else if (codigo == "JM") {
        // Como mucho una vuelta de disco de cada vez.
        long d = params.toInt();
        if (d == 0 || labs(d) > PASOS_POR_FILTRO * NUM_FILTROS) {
            Serial.print("ER:PARAMS#");
        } else {
            _rueda.moverManual(d, pasos);
            Serial.print("OK#");
        }
    }
    else if (codigo == "TM") { _telemetria = params == "1"; Serial.print("OK#"); }
    else Serial.print("ER#");
}
