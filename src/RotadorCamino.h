#pragma once
// Destino del rotador por el camino más corto.
//
// La posición física del motor (pasos) no se recorta a una vuelta: tras
// varios giros puede valer cualquier cosa. Lo que se pide (por :SN# o por
// ALPACA) es un ángulo de 0 a 360. Si se usara ese ángulo tal cual como
// destino físico, ir de 1 a 359 grados daría 358 grados de vuelta en vez de
// 2 hacia atrás, que es lo que pasaba al corregir el ángulo desde NINA cerca
// del 0. Aquí se toma la diferencia más corta (como mucho media vuelta) y se
// suma a la posición actual.

#include <math.h>
#include "Config.h"

// objetivoLogico: pasos desde el 0 lógico, en cualquier rango.
inline long destinoRotadorCortoPasos(long actual, long objetivoLogico) {
    long porVuelta = lround(360.0 * PASOS_POR_GRADO);
    if (porVuelta <= 0) return actual;

    long objetivo = objetivoLogico % porVuelta;
    if (objetivo < 0) objetivo += porVuelta;
    long ahora = (actual - POSICION_CENTRAL) % porVuelta;
    if (ahora < 0) ahora += porVuelta;

    long delta = objetivo - ahora;
    if (delta > porVuelta / 2) delta -= porVuelta;
    else if (delta < -porVuelta / 2) delta += porVuelta;
    return actual + delta;
}

inline long destinoRotadorCortoGrados(long actual, double grados) {
    return destinoRotadorCortoPasos(actual, lround(grados * PASOS_POR_GRADO));
}
