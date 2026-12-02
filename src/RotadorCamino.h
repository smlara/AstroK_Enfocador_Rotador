#pragma once
// Posición del rotador y límite de cables.
//
// El contador del motor (stepper.currentPosition()) cuenta pasos desde el
// punto en que los cables están neutros, y nunca sale de media vuelta a cada
// lado: el recorrido total es una vuelta como mucho, para no retorcer los
// cables de la cámara. Ese punto se fija con el reset de posición (pulsación
// larga o la web) y se guarda en EEPROM con la posición, así que sobrevive a
// los reinicios.
//
// El ángulo que ve el cliente (ASCOM, ALPACA, NINA, la pantalla) es el
// contador más un desfase. Sync solo cambia el desfase: si moviera el
// contador, se perdería dónde están los cables neutros.
//
// Para ir a un ángulo hay un único destino dentro de la ventana de ±180
// grados, y ese es el que se usa aunque el camino corto fuera por el otro
// lado. Ejemplo: de 0 a 180, luego a 359 (va a -1, hacia atrás) y luego a 5
// (+6), sin pasar nunca de una vuelta.

#include <math.h>
#include "Config.h"

// angulo lógico = contador + rotadorDesfasePasos. Definido en main.cpp.
extern long rotadorDesfasePasos;

inline long rotadorPasosPorVuelta() {
    long n = lround(360.0 * PASOS_POR_GRADO);
    return n > 0 ? n : 1;
}

inline long rotadorModulo(long v, long n) {
    v %= n;
    return v < 0 ? v + n : v;
}

// Pasos lógicos (0..vuelta-1) correspondientes a una posición del contador.
inline long rotadorLogico(long fisico) {
    return rotadorModulo(fisico - POSICION_CENTRAL + rotadorDesfasePasos, rotadorPasosPorVuelta());
}

inline double rotadorGrados(long fisico) {
    double g = rotadorLogico(fisico) / (double)PASOS_POR_GRADO;
    return g >= 360.0 ? 0.0 : g;
}

// Acota el contador a la ventana de los cables: [-media vuelta, +media vuelta].
inline long rotadorAcotar(long fisico) {
    long media = rotadorPasosPorVuelta() / 2;
    if (fisico > POSICION_CENTRAL + media) return POSICION_CENTRAL + media;
    if (fisico < POSICION_CENTRAL - media) return POSICION_CENTRAL - media;
    return fisico;
}

// Destino del contador para llegar a objetivoLogico (pasos desde el 0
// lógico, en cualquier rango) sin salir de la ventana.
inline long rotadorDestinoPasos(long actual, long objetivoLogico) {
    long n = rotadorPasosPorVuelta();
    long media = n / 2;
    // Único representante en [-media, -media + n): la ventana.
    long rel = rotadorModulo(objetivoLogico - rotadorDesfasePasos + media, n) - media;
    // En el borde exacto (180 grados) valen los dos extremos: el más cercano.
    long alt = rel + n;
    if (alt <= media && labs(POSICION_CENTRAL + alt - actual) < labs(POSICION_CENTRAL + rel - actual)) {
        rel = alt;
    }
    return POSICION_CENTRAL + rel;
}

inline long rotadorDestinoGrados(long actual, double grados) {
    return rotadorDestinoPasos(actual, lround(grados * PASOS_POR_GRADO));
}

// Sync: que la posición actual pase a valer este ángulo, sin mover el motor.
inline void rotadorSincronizarPasos(long fisico, long objetivoLogico) {
    rotadorDesfasePasos = rotadorModulo(objetivoLogico - (fisico - POSICION_CENTRAL),
                                        rotadorPasosPorVuelta());
}
