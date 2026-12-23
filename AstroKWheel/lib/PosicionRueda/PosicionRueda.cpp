#include "PosicionRueda.h"
#include <math.h>
#include <stdlib.h>

static int filtroModulo(int f) {
    f = (f - 1) % NUM_FILTROS;
    return (f < 0 ? f + NUM_FILTROS : f) + 1;
}

// =================================================================
// DetectorIman
// =================================================================

DetectorIman::DetectorIman() { reiniciar(); }

void DetectorIman::reiniciar() {
    _hayPrevia = false;
    _dentro = false;
    _completo = false;
    _signo = 0;
    _previa = 0;
    _inicio = 0;
    _pico = 0;
    _suma = 0;
    _sumaPos = 0;
}

bool DetectorIman::muestra(long pasos, int desvioMv, const ParametrosRueda &p, PasoIman &iman) {
    int fuerza = abs(desvioMv);
    int signo = desvioMv < 0 ? -1 : 1;
    bool primera = !_hayPrevia;
    long avance = primera ? 0 : labs(pasos - _previa);
    _previa = pasos;
    _hayPrevia = true;

    if (!_dentro) {
        if (fuerza < p.umbralMv) return false;
        _dentro = true;
        // Si ya se ve en la primera muestra, no se sabe cuánto queda detrás.
        _completo = !primera;
        _signo = signo;
        _inicio = pasos;
        _pico = fuerza;
        _suma = 0;
        _sumaPos = 0;
        return false;
    }

    // Se sale con algo menos de señal de la que hizo falta para entrar: sin
    // esa histéresis, el ruido en el borde partiría un imán en varios.
    if (signo == _signo && fuerza >= p.umbralMv * 7 / 10) {
        if (fuerza > _pico) _pico = fuerza;
        // Se pesa por lo avanzado, no por muestra: si el bucle se entretiene
        // o el motor frena, las muestras no caen a pasos regulares.
        double peso = (double)fuerza * avance;
        _suma += peso;
        _sumaPos += peso * (pasos - _inicio);
        return false;
    }

    _dentro = false;
    long ancho = labs(pasos - _inicio);
    if (ancho < p.anchoMinimoPasos || _suma <= 0) return false;

    iman.invertido = (_signo < 0) == p.iman1Baja;
    iman.completo = _completo;
    iman.centro = _inicio + lround(_sumaPos / _suma);
    iman.fin = pasos;
    iman.ancho = ancho;
    iman.picoMv = _pico;
    return true;
}

// =================================================================
// PosicionRueda
// =================================================================

PosicionRueda::PosicionRueda(const ParametrosRueda &p)
    : _p(p), _estado(RUEDA_REPOSO), _error(ERROR_NINGUNO), _pedirParada(false),
      _destino(0), _velocidad(p.velocidadViaje), _hayRef(false), _filtroRef(1),
      _posRef(0), _sentidoRef(0), _pedido(1), _centrado(false), _sentido(1),
      _inicioTramo(0), _hito(0), _normalesSeguidos(0), _reintentos(0), _desvio(0),
      _pico(0), _ancho(0), _entreImanes(0), _correcciones(0), _cronometro(false),
      _desdeMs(0) {}

void PosicionRueda::entrar(EstadoRueda e, long destino, float velocidad) {
    _estado = e;
    _destino = destino;
    _velocidad = velocidad;
    _cronometro = false;
}

void PosicionRueda::empezarTramo(long pasos) {
    _detector.reiniciar();
    _inicioTramo = pasos;
    _hito = pasos;
    _centrado = false;
    _error = ERROR_NINGUNO;
    _pedirParada = false;
    _reintentos = 0;
}

void PosicionRueda::buscarReferencia(long pasos) {
    _pedido = 1;
    empezarTramo(pasos);
    _hayRef = false;
    _normalesSeguidos = 0;
    _sentido = 1;
    // El tope lo pone la vigilancia de actualizar(), no este destino.
    entrar(RUEDA_BUSCANDO, pasos + (NUM_FILTROS + 3) * _p.pasosPorFiltro, _p.velocidadViaje);
}

bool PosicionRueda::irA(int filtro, long pasos) {
    if (filtro < 1 || filtro > NUM_FILTROS) return false;
    if (filtroActual() == filtro) return true;
    if (!_hayRef) {
        buscarReferencia(pasos);
        _pedido = filtro;
        return true;
    }
    _pedido = filtro;
    empezarTramo(pasos);
    planificar(pasos);
    return true;
}

void PosicionRueda::moverManual(long delta, long pasos) {
    empezarTramo(pasos);
    // Aquí no se cuentan imanes, así que la referencia deja de valer.
    _hayRef = false;
    entrar(RUEDA_MANUAL, pasos + delta, _p.velocidadViaje);
}

void PosicionRueda::parar() {
    if (!enMovimiento()) return;
    // La referencia se conserva: los pasos siguen contando mientras frena.
    // En la búsqueda aún no la había, y en manual tampoco.
    _centrado = false;
    _estado = RUEDA_REPOSO;
    _pedirParada = true;
}

bool PosicionRueda::consumirParada() {
    bool p = _pedirParada;
    _pedirParada = false;
    return p;
}

void PosicionRueda::fallar(ErrorRueda e) {
    _error = e;
    _estado = RUEDA_ERROR;
    _hayRef = false;
    _centrado = false;
    _pedirParada = true;
}

// Camino corto hasta el filtro pedido desde donde se está ahora. El viaje
// acaba siempre antes del imán (en sentido positivo), listo para barrerlo:
// yendo hacia atrás eso obliga a pasarlo entero.
void PosicionRueda::planificar(long pasos) {
    int k = _pedido - _filtroRef;
    long mejor = 0;
    bool hay = false;
    for (int v = -1; v <= 1; v++) {
        long centro = _posRef + (long)(k + v * NUM_FILTROS) * _p.pasosPorFiltro;
        if (!hay || labs(centro - pasos) < labs(mejor - pasos)) {
            mejor = centro;
            hay = true;
        }
    }
    long destino = mejor - _p.margenPasos;
    _sentido = destino >= pasos ? 1 : -1;
    entrar(RUEDA_VIAJANDO, destino, _p.velocidadViaje);
}

bool PosicionRueda::referenciar(const PasoIman &iman, long pasos) {
    // Cuántos imanes hay entre la referencia y este. Nunca más de uno: entre
    // medias se habrían visto. Un hueco más largo es que el rodillo ha
    // patinado, no que falte un imán.
    // Si el movimiento empezó encima del imán, cuenta dónde empezó: si patina
    // al arrancar, el paso en que se deja de ver puede quedar muy lejos.
    long base = iman.completo ? iman.centro : _inicioTramo;
    long k = lround((double)(base - _posRef) / _p.pasosPorFiltro);
    if (k > 1) k = 1;
    if (k < -1) k = -1;

    long pos = iman.completo ? iman.centro : iman.fin - _sentido * _ancho / 2;
    int filtro = filtroModulo(_filtroRef + (int)k);

    if (iman.completo && k == _sentido && _sentidoRef == _sentido) {
        _entreImanes = labs(iman.centro - _posRef);
        if (labs(_entreImanes - _p.pasosPorFiltro) > _p.pasosPorFiltro / 10) _correcciones++;
    }

    _hito = pasos;
    // Un imán visto a medias solo da un centro aproximado: sirve si el rodillo
    // ha patinado al arrancar; si no, vale más el que ya se tenía.
    if (iman.completo || k != 0 || labs(pos - _posRef) > _ancho / 2) {
        _posRef = pos;
        _sentidoRef = iman.completo ? _sentido : 0;
    }

    if (iman.invertido) {
        // Solo hay uno: diga lo que diga la cuenta, es el 1.
        if (filtro != 1) _correcciones++;
        filtro = 1;
    } else if (filtro == 1) {
        _correcciones++;
        return false;
    }
    _filtroRef = filtro;
    return true;
}

void PosicionRueda::imanEnBusqueda(const PasoIman &iman, long pasos) {
    _hito = pasos;
    if (!iman.invertido) {
        if (++_normalesSeguidos >= NUM_FILTROS) fallar(ERROR_SIN_REFERENCIA);
        return;
    }
    _hayRef = true;
    _filtroRef = 1;
    _posRef = iman.centro;
    _sentidoRef = iman.completo ? 1 : 0;
    planificar(pasos);
}

void PosicionRueda::imanEnViaje(const PasoIman &iman, long pasos) {
    if (!referenciar(iman, pasos)) {
        int pedido = _pedido;
        buscarReferencia(pasos);
        _pedido = pedido;
        return;
    }
    // Con la referencia recién corregida se recalcula el resto del viaje. Si
    // este era el pedido, ya solo queda colocarse antes de él.
    if (_filtroRef == _pedido && iman.completo)
        entrar(RUEDA_ATRAS, _posRef - _p.margenPasos, _p.velocidadViaje);
    else
        planificar(pasos);
}

void PosicionRueda::imanEnBarrido(const PasoIman &iman, long pasos) {
    if (!iman.completo) {
        // El barrido empezó encima del imán: hay que retroceder más.
        _posRef = iman.fin - _ancho / 2;
        repetirBarrido();
        return;
    }
    if (!referenciar(iman, pasos)) {
        int pedido = _pedido;
        buscarReferencia(pasos);
        _pedido = pedido;
        return;
    }
    if (_filtroRef != _pedido) {
        planificar(pasos);
        return;
    }
    entrar(RUEDA_RETROCEDIENDO, _posRef - _p.holguraPasos, _p.velocidadBarrido);
}

void PosicionRueda::repetirBarrido() {
    if (++_reintentos > _p.maxReintentos) {
        fallar(ERROR_NO_CENTRA);
        return;
    }
    entrar(RUEDA_ATRAS, _posRef - _p.margenPasos, _p.velocidadViaje);
}

// true cuando la condición lleva `ms` cumpliéndose seguida.
bool PosicionRueda::lleva(bool condicion, unsigned long ms, unsigned long ahoraMs) {
    if (!condicion) {
        _cronometro = false;
        return false;
    }
    if (!_cronometro) {
        _cronometro = true;
        _desdeMs = ahoraMs;
    }
    return ahoraMs - _desdeMs >= ms;
}

void PosicionRueda::actualizar(long pasos, int mv, bool parado, unsigned long ahoraMs) {
    _desvio = mv - _p.reposoMv;

    if (_estado == RUEDA_ERROR) return;

    if (_estado == RUEDA_REPOSO) {
        // Si alguien gira la rueda a mano, deja de verse el imán. Se olvida la
        // posición; el próximo irA() empieza buscando el 1.
        if (_centrado && lleva(abs(_desvio) < _p.umbralMv, 500, ahoraMs)) {
            _centrado = false;
            _hayRef = false;
        }
        return;
    }

    if (_estado == RUEDA_ASENTANDO) {
        if (!lleva(true, _p.asentarMs, ahoraMs)) return;
        bool signoBueno = ((_desvio < 0) == _p.iman1Baja) == (_filtroRef == 1);
        if (signoBueno && abs(_desvio) >= (long)_pico * _p.centradoMinPct / 100) {
            _centrado = true;
            entrar(RUEDA_REPOSO, pasos, _p.velocidadViaje);
        } else {
            repetirBarrido();
        }
        return;
    }

    if (_estado == RUEDA_MANUAL) {
        if (parado) entrar(RUEDA_REPOSO, pasos, _p.velocidadViaje);
        return;
    }

    if (lleva(mv < _p.sensorMinMv, 300, ahoraMs)) {
        fallar(ERROR_SENSOR);
        return;
    }

    PasoIman iman;
    bool visto = false;
    if (_estado == RUEDA_BUSCANDO || _estado == RUEDA_VIAJANDO || _estado == RUEDA_BARRIENDO) {
        visto = _detector.muestra(pasos, _desvio, _p, iman);
        if (visto && iman.completo) {
            _ancho = iman.ancho;
            _pico = iman.picoMv;
        }
        // Media separación de propina para lo que pueda patinar el rodillo. Más
        // allá, o el disco no se mueve o falta un imán.
        if (!visto && labs(pasos - _hito) > _p.pasosPorFiltro * 3 / 2) {
            fallar(ERROR_SIN_IMAN);
            return;
        }
    }

    switch (_estado) {
        case RUEDA_BUSCANDO:
            if (visto) imanEnBusqueda(iman, pasos);
            break;

        case RUEDA_VIAJANDO:
            if (visto) {
                imanEnViaje(iman, pasos);
            } else if (parado) {
                if (_sentido > 0) {
                    // Lo normal: el imán queda justo delante.
                    entrar(RUEDA_BARRIENDO, _hito + _p.pasosPorFiltro * 2, _p.velocidadBarrido);
                } else {
                    // Hacia atrás ya tendría que haber pasado: ha patinado. Se
                    // sigue despacio hasta verlo.
                    entrar(RUEDA_VIAJANDO, _hito - _p.pasosPorFiltro * 2, _p.velocidadBarrido);
                }
            }
            break;

        case RUEDA_ATRAS:
            if (parado) {
                _detector.reiniciar();
                _sentido = 1;
                _sentidoRef = 0; // el centro visto hacia atrás incluye la holgura
                _inicioTramo = pasos;
                _hito = pasos;
                entrar(RUEDA_BARRIENDO, pasos + _p.pasosPorFiltro * 2, _p.velocidadBarrido);
            }
            break;

        case RUEDA_BARRIENDO:
            if (visto) imanEnBarrido(iman, pasos);
            break;

        case RUEDA_RETROCEDIENDO:
            if (parado) entrar(RUEDA_CENTRANDO, _posRef, _p.velocidadBarrido);
            break;

        case RUEDA_CENTRANDO:
            if (parado) entrar(RUEDA_ASENTANDO, _posRef, _p.velocidadBarrido);
            break;

        default:
            break;
    }
}
