#pragma once
// Rueda simulada: motor, holgura, rodillo que patina, disco con cinco imanes y
// sensor con ruido. Un tick es 1 ms. No pretende acertar con la señal real (no
// se ha medido), sino poner a prueba la lógica con una que se le parezca.
#include <math.h>
#include <stdlib.h>
#include "PosicionRueda.h"

static const long P = 36785; // pasos por filtro del diseño

inline ParametrosRueda parametrosPrueba() {
    ParametrosRueda p;
    p.pasosPorFiltro = P;
    p.reposoMv = 1650;
    p.umbralMv = 200;
    p.sensorMinMv = 100;
    p.iman1Baja = true;
    p.anchoMinimoPasos = 400;
    p.margenPasos = 5000;
    p.holguraPasos = 1000;
    p.velocidadViaje = 2400;
    p.velocidadBarrido = 1200;
    p.asentarMs = 300;
    p.centradoMinPct = 80;
    p.maxReintentos = 2;
    return p;
}

struct SimRueda {
    PosicionRueda rueda;
    double motor = 0;     // pasos dados
    double vel = 0;       // pasos/s
    double disco;         // posición del disco, en pasos equivalentes
    double juego = 0;     // dónde está el motor dentro de la holgura
    double holgura = 300;
    double patina = 0;    // fracción del giro que se pierde (1 = no arrastra)
    double pasosReales = P; // lo que de verdad hay entre imanes
    double ruidoMv = 15;
    double picoMv = 600;
    double anchoSigma = 1000; // en pasos
    double reposoMv = 1650;
    bool sensorSuelto = false;
    bool hayIman[NUM_FILTROS] = {true, true, true, true, true};
    bool todosIguales = false;
    unsigned long ms = 0;
    double recorrido = 0;
    unsigned semilla = 1;

    SimRueda(double discoInicial, ParametrosRueda p = parametrosPrueba())
        : rueda(p), disco(discoInicial) {}

    double azar() { // -1..1, repetible
        semilla = semilla * 1103515245u + 12345u;
        return ((semilla >> 16) & 0x7fff) / 16383.5 - 1.0;
    }

    int leerMv() {
        if (sensorSuelto) return 3;
        double v = reposoMv + ruidoMv * azar();
        double vuelta = pasosReales * NUM_FILTROS;
        for (int i = 0; i < NUM_FILTROS; i++) {
            if (!hayIman[i]) continue;
            double d = fmod(disco - i * pasosReales, vuelta);
            if (d > vuelta / 2) d -= vuelta;
            if (d < -vuelta / 2) d += vuelta;
            double s = picoMv * exp(-d * d / (2 * anchoSigma * anchoSigma));
            v += (i == 0 && !todosIguales) ? -s : s;
        }
        if (v < 0) v = 0;
        if (v > 2500) v = 2500; // el ADC del C3 no da más
        return (int)v;
    }

    void mover(double d) {
        motor += d;
        recorrido += fabs(d);
        juego += d;
        double empuje = 0;
        if (juego > holgura) { empuje = juego - holgura; juego = holgura; }
        if (juego < 0) { empuje = juego; juego = 0; }
        disco += empuje * (1 - patina);
    }

    bool parado() const { return vel == 0 && fabs(rueda.destino() - motor) < 0.5; }

    // Motor con la rampa de AccelStepper: si le cambian el destino en marcha
    // frena antes de dar la vuelta, y puede pasarse y volver.
    void tick() {
        const double a = 1.2; // 1200 pasos/s2, en pasos/s por ms
        double falta = rueda.destino() - motor;
        double tope = rueda.velocidad();
        double frenada = vel * vel / (2 * a * 1000);
        bool haciaAlli = vel * falta > 0;
        if (vel != 0 && (!haciaAlli || frenada >= fabs(falta))) {
            double antes = vel;
            vel += vel > 0 ? -a : a;
            if (vel * antes < 0) vel = 0;
        } else if (fabs(falta) >= 0.5) {
            vel += falta > 0 ? a : -a;
        }
        if (vel > tope) vel = tope;
        if (vel < -tope) vel = -tope;
        double d = vel / 1000;
        if (fabs(falta) < 2 && fabs(vel) < 80) { d = falta; vel = 0; }
        if (d != 0) mover(d);
        ms++;
        rueda.actualizar(lround(motor), leerMv(), parado(), ms);
        if (rueda.consumirParada())
            rueda.fijarDestino(lround(motor + (vel > 0 ? 1 : -1) * vel * vel / (2 * a * 1000)));
    }

    // Hasta que se pare, con un tope de 5 minutos simulados.
    bool esperar() {
        for (long i = 0; i < 300000; i++) {
            if (!rueda.enMovimiento() && vel == 0) return true;
            tick();
        }
        return false;
    }

    void correr(long n) { for (long i = 0; i < n; i++) tick(); }

    bool irA(int filtro) { return rueda.irA(filtro, lround(motor)) && esperar(); }
    bool buscar() { rueda.buscarReferencia(lround(motor)); return esperar(); }

    // Filtro que hay de verdad delante y a cuántos pasos de su centro.
    int filtroReal() const {
        long n = lround(disco / pasosReales) % NUM_FILTROS;
        return (int)(n < 0 ? n + NUM_FILTROS : n) + 1;
    }
    double errorPasos() const { return disco - lround(disco / pasosReales) * pasosReales; }
};
