#include <Arduino.h>
#include <AccelStepper.h>
#include <PosicionRueda.h>
#include <esp_log.h>

#include "Config.h"
#include "ExternalDisplay.h"
#include "HallSensor.h"
#include "ManualEncoder.h"
#include "TMC2226Manager.h"
#include "WheelProtocol.h"

// --- INSTANCIAS ---

static ParametrosRueda parametros() {
    ParametrosRueda p;
    p.pasosPorFiltro = PASOS_POR_FILTRO;
    p.reposoMv = HALL_REPOSO_MV;
    p.umbralMv = HALL_UMBRAL_MV;
    p.sensorMinMv = HALL_MINIMO_MV;
    p.iman1Baja = IMAN_1_BAJA;
    p.anchoMinimoPasos = IMAN_ANCHO_MINIMO;
    p.margenPasos = BARRIDO_MARGEN;
    p.holguraPasos = CENTRADO_HOLGURA;
    p.velocidadViaje = MOTOR_MAX_SPEED;
    p.velocidadBarrido = BARRIDO_VELOCIDAD;
    p.asentarMs = CENTRADO_ESPERA_MS;
    p.centradoMinPct = CENTRADO_MIN_PCT;
    p.maxReintentos = CENTRADO_REINTENTOS;
    return p;
}

AccelStepper stepper(AccelStepper::DRIVER, PIN_STEP, PIN_DIR);
ExternalDisplay oled;
TMC2226Manager tmcDriver;
HallSensor hall(PIN_HALL);
ManualEncoder manualControl(PIN_ENC_S1, PIN_ENC_S2, PIN_ENC_SW);
PosicionRueda rueda(parametros());
WheelProtocol protocolo(rueda, tmcDriver);

static const char *const nombres[NUM_FILTROS] = NOMBRES_FILTROS;

int seleccion = 0;  // filtro elegido con el mando y sin confirmar; 0 = ninguno
unsigned long tiempoSeleccion = 0;

void setup() {
    Serial.begin(SERIAL_BAUD);
    // Con la telemetria encendida y nadie leyendo, cada envio esperaria 250 ms
    // y el motor iria a tirones.
    Serial.setTxTimeoutMs(2);
    esp_log_level_set("*", ESP_LOG_NONE);

    oled.begin();

    tmcDriver.begin(MOTOR_CURRENT_MA, MOTOR_MICROSTEPS, MOTOR_HOLD_CURRENT_MA);
    pinMode(PIN_ENA, OUTPUT);
    digitalWrite(PIN_ENA, LOW);

    stepper.setPinsInverted(INVERTIR_SENTIDO, false, false);
    stepper.setMaxSpeed(MOTOR_MAX_SPEED);
    stepper.setAcceleration(MOTOR_ACCELERATION);

    manualControl.begin();
    hall.begin();

    // La posicion no se guarda al apagar: la rueda se puede girar a mano. Al
    // encender siempre se busca el iman del filtro 1.
    rueda.buscarReferencia(stepper.currentPosition());
}

// Girar elige y pulsar confirma. En marcha, pulsar para.
void atenderMando() {
    manualControl.leer();
    long pasos = stepper.currentPosition();

    int giro = manualControl.checkGiro();
    if (giro != 0) {
        oled.despertar();
        int base = seleccion != 0 ? seleccion : rueda.filtroPedido();
        seleccion = ((base - 1 + giro) % NUM_FILTROS + NUM_FILTROS) % NUM_FILTROS + 1;
        tiempoSeleccion = millis();
    }
    if (seleccion != 0 && millis() - tiempoSeleccion > SELECCION_CADUCA_MS) seleccion = 0;

    if (manualControl.checkPulsacion()) {
        oled.despertar();
        if (rueda.enMovimiento()) {
            rueda.parar();
            seleccion = 0;
        } else if (seleccion != 0) {
            rueda.irA(seleccion, pasos);
            seleccion = 0;
        } else if (rueda.filtroActual() == 0) {
            // Parada a medias, en error o girada a mano: reintentar.
            rueda.irA(rueda.filtroPedido(), pasos);
        }
    }

    if (manualControl.checkLarga()) {
        oled.despertar();
        seleccion = 0;
        rueda.buscarReferencia(pasos);
    }
}

void actualizarPantalla() {
    char pequeno[12] = "";
    const char *grande;

    if (seleccion != 0) {
        grande = nombres[seleccion - 1];
        strcpy(pequeno, "ir?");
    } else if (rueda.estado() == RUEDA_ERROR) {
        switch (rueda.error()) {
            case ERROR_SIN_IMAN:       grande = "SIN IMAN"; break;
            case ERROR_SIN_REFERENCIA: grande = "SIN IMAN 1"; break;
            case ERROR_NO_CENTRA:      grande = "NO CENTRA"; break;
            case ERROR_SENSOR:         grande = "SENSOR"; break;
            default:                   grande = "ERROR"; break;
        }
    } else if (rueda.estado() == RUEDA_MANUAL) {
        grande = "MANUAL";
    } else if (rueda.enMovimiento()) {
        grande = nombres[rueda.filtroPedido() - 1];
        strcpy(pequeno, rueda.referenciaConocida() ? "-->" : "buscando");
    } else if (rueda.filtroActual() != 0) {
        grande = nombres[rueda.filtroActual() - 1];
        strcpy(pequeno, "OK");
    } else {
        grande = "PARADA";
    }
    // Un error se queda en pantalla hasta que alguien lo atienda.
    bool activo = rueda.enMovimiento() || rueda.estado() == RUEDA_ERROR || seleccion != 0;
    oled.actualizar(grande, pequeno, activo);
}

void loop() {
    // 1. Comunicacion PC y mando
    protocolo.procesarSerial(stepper.currentPosition());
    atenderMando();

    // 2. Posicion
    if (hall.leer()) {
        bool parado = stepper.distanceToGo() == 0 && stepper.speed() == 0 &&
                      stepper.targetPosition() == rueda.destino();
        rueda.actualizar(stepper.currentPosition(), hall.mv(), parado, millis());
        protocolo.telemetria(stepper.currentPosition(), hall.mv());
    }

    // 3. Movimiento motor
    if (rueda.consumirParada()) {
        // stop() calcula donde queda frenando con la rampa; ese es el destino.
        stepper.stop();
        rueda.fijarDestino(stepper.targetPosition());
    }
    if (stepper.maxSpeed() != rueda.velocidad() && stepper.speed() == 0)
        stepper.setMaxSpeed(rueda.velocidad());
    stepper.moveTo(rueda.destino());
    stepper.run();

    // 4. Pantalla. Solo se vuelca si cambia algo: cada volcado son ~25 ms sin
    // dar pasos.
    static unsigned long ultimaActualizacionOled = 0;
    if (millis() - ultimaActualizacionOled > 250) {
        ultimaActualizacionOled = millis();
        actualizarPantalla();
    }
}
