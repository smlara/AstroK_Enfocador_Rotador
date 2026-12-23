#pragma once
// Posición de la rueda de filtros a partir de cinco imanes y un sensor Hall.
//
// Aquí no hay nada de Arduino: entran los pasos del motor, la tensión del
// sensor y el reloj, y salen un destino y una velocidad. Así la misma lógica
// corre en la placa y en las pruebas del PC con señal simulada
// (test/test_posicion).
//
// Los imanes van cada 72 grados, uno por filtro. El del filtro 1 está pegado
// al revés y baja la tensión; los otros cuatro la suben. En reposo el sensor
// da cerca de la mitad de la alimentación.
//
// Los pasos del motor solo sirven de guía, porque el rodillo arrastra el disco
// por rozamiento y puede patinar. Quien manda es el sensor: cada imán que pasa
// vuelve a fijar la referencia (posRef, el paso en que se vio su centro, y
// filtroRef, cuál era).
//
// Para llegar a un filtro se va por el camino corto, pero el centrado se hace
// siempre girando en sentido positivo: se barre el imán despacio, se calcula su
// centro, se retrocede un poco más que la holgura y se vuelve hacia delante
// hasta el centro. Así la holgura de la reductora queda siempre al mismo lado.

#define NUM_FILTROS 5

struct ParametrosRueda {
    long pasosPorFiltro;        // micropasos entre dos imanes (72 grados)
    int  reposoMv;              // tensión sin imán delante
    int  umbralMv;              // desviación mínima para dar por visto un imán
    int  sensorMinMv;           // por debajo, el sensor está suelto o en corto
    bool iman1Baja;             // true: el imán del filtro 1 baja la tensión
    long anchoMinimoPasos;      // una señal más estrecha es ruido, no un imán
    long margenPasos;           // desde qué distancia al centro empieza el barrido
    long holguraPasos;          // retroceso antes del centrado final
    float velocidadViaje;       // micropasos/s
    float velocidadBarrido;     // micropasos/s
    unsigned long asentarMs;    // espera con el motor parado antes de comprobar
    int  centradoMinPct;        // % del pico que hay que ver al terminar
    int  maxReintentos;         // barridos extra si no queda centrado
};

enum EstadoRueda {
    RUEDA_REPOSO,
    RUEDA_BUSCANDO,      // girando hasta ver el imán invertido
    RUEDA_VIAJANDO,      // hacia el filtro pedido, contando imanes
    RUEDA_ATRAS,         // a colocarse antes del imán para barrerlo
    RUEDA_BARRIENDO,     // despacio y hacia delante por encima del imán
    RUEDA_RETROCEDIENDO, // a centro - holgura
    RUEDA_CENTRANDO,     // hacia delante hasta el centro
    RUEDA_ASENTANDO,     // parado, comprobando la señal
    RUEDA_MANUAL,        // movimiento suelto en pasos (pruebas y calibración)
    RUEDA_ERROR
};

enum ErrorRueda {
    ERROR_NINGUNO = 0,
    ERROR_SIN_IMAN,       // no aparece un imán donde tocaba, ni patinando
    ERROR_SIN_REFERENCIA, // pasan imanes, pero nunca el invertido
    ERROR_NO_CENTRA,      // al parar, la señal no es la del pico
    ERROR_SENSOR          // tensión imposible: cable suelto o en corto
};

// Un imán visto de principio a fin.
struct PasoIman {
    bool invertido;
    bool completo;  // false: el movimiento empezó ya encima de él
    long centro;    // centro de la señal, en pasos
    long fin;       // paso en que dejó de verse
    long ancho;
    int  picoMv;    // desviación máxima, sin signo
};

// Convierte la señal en imanes. El centro es la media de las posiciones pesada
// por la señal, no la muestra más alta: con ruido, o si el sensor satura y el
// pico sale plano, la más alta puede caer en cualquier parte.
class DetectorIman {
public:
    DetectorIman();
    void reiniciar();
    // Devuelve true cuando un imán acaba de pasar, y lo deja en `iman`.
    bool muestra(long pasos, int desvioMv, const ParametrosRueda &p, PasoIman &iman);

private:
    bool _hayPrevia;
    bool _dentro;
    bool _completo;
    int _signo;
    long _previa;
    long _inicio;
    int _pico;
    double _suma;
    double _sumaPos; // relativa a _inicio, para no perder precisión
};

class PosicionRueda {
public:
    explicit PosicionRueda(const ParametrosRueda &p);

    // Órdenes. irA devuelve false si el filtro no existe.
    void buscarReferencia(long pasos);
    bool irA(int filtro, long pasos);
    void moverManual(long delta, long pasos);
    void parar();

    // Una llamada por muestra del sensor. `parado` es que el motor ha llegado
    // a destino() y no se mueve.
    void actualizar(long pasos, int mv, bool parado, unsigned long ahoraMs);

    // Lo que tiene que hacer el motor. La velocidad solo cambia con el motor
    // parado.
    long destino() const { return _destino; }
    float velocidad() const { return _velocidad; }

    // true una sola vez cuando hay que frenar ya. Quien mueve el motor frena
    // con su rampa y dice con fijarDestino() dónde va a quedar.
    bool consumirParada();
    void fijarDestino(long pasos) { _destino = pasos; }

    EstadoRueda estado() const { return _estado; }
    ErrorRueda error() const { return _error; }
    bool enMovimiento() const { return _estado != RUEDA_REPOSO && _estado != RUEDA_ERROR; }
    // Filtro centrado ahora mismo, de 1 a 5, o 0 si no hay ninguno.
    int filtroActual() const { return _centrado ? _filtroRef : 0; }
    int filtroPedido() const { return _pedido; }
    bool referenciaConocida() const { return _hayRef; }

    // Para calibrar (comando :DW#).
    int desvioMv() const { return _desvio; }
    int picoMv() const { return _pico; }
    long anchoIman() const { return _ancho; }
    long pasosEntreImanes() const { return _entreImanes; }
    int correcciones() const { return _correcciones; }

private:
    ParametrosRueda _p;
    DetectorIman _detector;

    EstadoRueda _estado;
    ErrorRueda _error;
    bool _pedirParada;
    long _destino;
    float _velocidad;

    bool _hayRef;
    int _filtroRef;     // 1..5
    long _posRef;
    int _sentidoRef;    // sentido en que se fijó posRef; 0 si fue aproximada
    int _pedido;
    bool _centrado;

    int _sentido;       // +1 o -1, el del tramo actual
    long _inicioTramo;  // dónde empezó el movimiento
    long _hito;         // inicio del tramo o último imán visto
    int _normalesSeguidos;
    int _reintentos;

    int _desvio;
    int _pico;
    long _ancho;
    long _entreImanes;
    int _correcciones;

    bool _cronometro;
    unsigned long _desdeMs;

    void entrar(EstadoRueda e, long destino, float velocidad);
    void empezarTramo(long pasos);
    void planificar(long pasos);
    void repetirBarrido();
    void fallar(ErrorRueda e);
    void imanEnBusqueda(const PasoIman &iman, long pasos);
    void imanEnViaje(const PasoIman &iman, long pasos);
    void imanEnBarrido(const PasoIman &iman, long pasos);
    // Actualiza la referencia con el imán visto. false: no cuadra con lo que
    // se esperaba y hay que volver a buscar el 1.
    bool referenciar(const PasoIman &iman, long pasos);
    bool lleva(bool condicion, unsigned long ms, unsigned long ahoraMs);
};
