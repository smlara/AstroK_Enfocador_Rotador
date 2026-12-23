# AstroKWheel: rueda de filtros motorizada

Firmware para motorizar la rueda manual de 5 filtros SVBONY SV133 con la placa del enfocador y rotador AstroK (ESP32-C3 SuperMini, TMC2226 y motor 35BYJ46 de 12 V).

**Estado: primera versión, sin probar con piezas reales.** Compila y la lógica de posición pasa sus pruebas con una señal simulada. Todavía no se ha montado en ninguna rueda ni se ha medido la señal de los imanes.

## Cómo sabe dónde está

El disco lleva cinco imanes, uno por filtro. El del filtro 1 va pegado al revés: baja la tensión del sensor, y los otros cuatro la suben.

1. Al encender gira hasta ver el imán invertido. Ese es el filtro 1.
2. Desde ahí va por el camino corto y cuenta los imanes que pasan. Cada uno corrige la cuenta de pasos, así que un patinazo del rodillo no se acumula.
3. Para centrar, barre el imán despacio, calcula su centro, retrocede y vuelve hacia delante hasta él. Siempre en el mismo sentido, para que la holgura no cuente.
4. Ya parado, comprueba que la señal es la del pico. Si no, repite hasta dos veces.

Se para y avisa si pasa filtro y medio sin ver ningún imán (`SIN IMAN`), si pasan cinco y ninguno es el invertido (`SIN IMAN 1`), si no consigue centrar (`NO CENTRA`) o si el sensor está suelto (`SENSOR`).

## Conexión del sensor SS49E

| Sensor | Placa |
|---|---|
| Salida | GPIO4, el pin MODE de `MODE1` (propuesto, sin confirmar) |
| GND | El otro pin de `MODE1` |
| 3,3 V | Conector de la pantalla o del encoder: `MODE1` no lo tiene |

**El jumper de `MODE1` tiene que estar quitado**, porque une la salida del sensor a masa. Para usar otro pin, `-D PIN_HALL=n` en `platformio.ini`. El resto de pines son los del enfocador y rotador.

## Mando

| Acción | Efecto |
|---|---|
| Girar | Elegir filtro |
| Pulsar | Ir al elegido. En marcha, parar. Tras un error, reintentar |
| Pulsar 3 s | Buscar otra vez el filtro 1 |

## Compilar y probar

Abre esta carpeta en PlatformIO, no la raíz del repositorio.

```bash
pio run -t upload       # compilar y cargar
pio test -e native      # pruebas de la lógica en el PC, sin placa
```

Los comandos por USB están en `src/WheelProtocol.h`.

## Qué falta calibrar con las piezas reales

Todo está en `src/Config.h`. En este orden:

1. **Arrastre del rodillo.** Antes de montar imanes ni sensor: `:JM36785#` mueve el motor lo que debería ser un filtro. Comprueba si saca la rueda de su enclavamiento y si patina. Al encender buscará el imán y dará `SIN IMAN` a los 25 s; es lo normal sin sensor (o `SENSOR` si la entrada queda cerca de 0 V).
2. **Señal del sensor.** `:TM1#` envía pasos y mV para verlos en una gráfica. Ajusta `HALL_REPOSO_MV` a lo que dé sin imán y `HALL_UMBRAL_MV` a un tercio del pico, más o menos.
3. **Tope de la medida.** El ADC del C3 solo mide bien hasta unos 2,5 V. Si los picos salen planos, el centrado sigue valiendo, pero conviene alejar el sensor.
4. **Polaridad.** Si el imán 1 sube la tensión en vez de bajarla, `IMAN_1_BAJA` a `false`.
5. **Sentido de giro.** Pide el filtro 2 y **mira cuál llega de verdad**. Si llega el 5, `INVERTIR_SENTIDO` a `true`. El firmware no puede notarlo solo, porque los imanes 2 a 5 son iguales.
6. **Pasos por filtro.** Ve dos filtros hacia delante y lee `ENTRE` con `:DW#`. Ponlo en `PASOS_POR_FILTRO`. El valor de ahora, 36785, sale de las medidas del diseño.
7. **Holgura.** `CENTRADO_HOLGURA` tiene que ser mayor que el juego de la reductora más lo que ceda la goma. Si el centrado queda corto siempre hacia el mismo lado, súbelo.
8. **Centrado y enclavamiento.** Al quedarse sin corriente, el enclavamiento de la rueda puede mover un poco el disco. Mira si el filtro queda centrado y si `CENTRADO_MIN_PCT` da falsos `NO CENTRA`.
9. **Velocidad.** 2400 pasos/s está medido con este motor en el rotador, no con este rodillo. En la simulación, ir al filtro de al lado tarda unos 28 s: 15 de viaje y el resto de centrar.
10. **Ancho del imán.** `ANCHO` en `:DW#`. `BARRIDO_MARGEN` tiene que ser claramente mayor que la mitad.
11. **Pantalla.** `OLED_ROTATION` según cómo quede en la caja, y los nombres de los filtros en `NOMBRES_FILTROS`.

## Qué no hace todavía

- No hay driver ASCOM, ALPACA, WiFi ni Bluetooth: solo mando y USB.
- La configuración se cambia recompilando, no se guarda en la placa.
- Si el rodillo patina justo en el último milímetro del centrado, solo se nota cuando la señal baja del 80 % del pico. En la simulación eso son unos 1,3 grados de disco.
