#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// =================================================================
// Motor 35BYJ46 (iman permanente, 48 pasos/vuelta, 42,5:1, 12 V)
// =================================================================
// Corriente, micropasos, velocidad y aceleracion son los que ya estan medidos
// en el rotador AstroK con este mismo motor (ver MOTOR_35BYJ46 en el Config.h
// de AstroK_Enfocador_Rotador). Tiene que ir conectado como bipolar. Lo que
// no se sabe todavia es si aqui, con el rodillo, tiene fuerza para sacar la
// rueda de cada enclavamiento.
#define MOTOR_MICROSTEPS 8
#define MOTOR_CURRENT_MA 100
// Sin corriente en reposo: el iman del motor por la reductora ya retiene, y
// el motor no calienta junto a la camara.
#define MOTOR_HOLD_CURRENT_MA 0
#define MOTOR_MAX_SPEED 2400
#define MOTOR_ACCELERATION 1200

// Sentido en que las posiciones suben: 1 -> 2 -> 3. Depende de por que lado
// del disco pisa el rodillo y de en que orden se hayan pegado los imanes.
// OJO: si queda al reves, el firmware no puede notarlo, porque los imanes 2 a
// 5 son iguales. Iria al 5 creyendo que es el 2. Hay que mirarlo a ojo.
#ifndef INVERTIR_SENTIDO
#define INVERTIR_SENTIDO false
#endif

// =================================================================
// Rueda e imanes. PENDIENTE DE CALIBRAR con las piezas reales
// =================================================================
// Micropasos entre dos imanes. Sale del diseno: una vuelta del disco son
// 11,27 del rodillo (goma de 13,2 mm), y una del rodillo son 2040 pasos
// enteros x 8. 2040 * 8 * 11,27 / 5 = 36785. A 2400 pasos/s, ~15 s por filtro.
// El valor real lo da :DW# en ENTRE, despues de un viaje de dos filtros.
#define PASOS_POR_FILTRO 36785L

// Tension del SS49E sin iman delante (la mitad de 3,3 V), y cuanto tiene que
// separarse para contar como iman.
#define HALL_REPOSO_MV 1650
#define HALL_UMBRAL_MV 200
// Por debajo de esto el sensor esta suelto o en corto. Tambien es lo que se
// lee con el jumper MODE1 puesto, que une su pin a masa.
#define HALL_MINIMO_MV 100
// El iman del filtro 1 baja la tension y los otros cuatro la suben. Si se
// pegan todos por la otra cara, poner false.
#ifndef IMAN_1_BAJA
#define IMAN_1_BAJA true
#endif

// Con el radio del diseno hay ~409 micropasos por mm en el circulo de los
// imanes (imanes a 71,9 mm del centro aprox.).
#define IMAN_ANCHO_MINIMO 400L    // ~1 mm: mas estrecho es ruido
#define BARRIDO_MARGEN 5000L      // ~12 mm antes del centro
// Tiene que superar la holgura de la reductora mas lo que ceda la goma.
#define CENTRADO_HOLGURA 1000L    // ~2,4 mm
#define BARRIDO_VELOCIDAD 1200

#define CENTRADO_ESPERA_MS 300
#define CENTRADO_MIN_PCT 80       // % del pico que hay que ver al parar
#define CENTRADO_REINTENTOS 2

// =================================================================
// Control manual y pantalla
// =================================================================
// Un filtro elegido con el mando y sin confirmar se olvida pasado este rato.
#define SELECCION_CADUCA_MS 10000UL
#define SERIAL_BAUD 115200

// Lo que sale en la pantalla para cada posicion, 7 letras como mucho. Aqui se
// pueden poner los nombres de los filtros ("HaOiii", "UV/IR"...).
#define NOMBRES_FILTROS { "Pos. 1", "Pos. 2", "Pos. 3", "Pos. 4", "Pos. 5" }

// =================================================================
// Driver TMC2226
// =================================================================
#define TMC_SERIAL_PORT Serial1
#define TMC_R_SENSE 0.11f
#define TMC_ADDRESS 0

// =================================================================
// Pines: PCB del enfocador y rotador con ESP32-C3 SuperMini
// =================================================================
#define PIN_STEP 5
#define PIN_DIR 6
#define PIN_ENA 7

#define TMC_UART_TX 21
#define TMC_UART_RX 20

#define PIN_SDA 8
#define PIN_SCL 9
// En algunas placas SuperMini el LED de GPIO8 es un WS2812 que toma el trafico
// I2C por datos de color. Ver fijarLed() en ExternalDisplay.cpp.
#define PIN_LED_RGB PIN_SDA
#define LED_RGB_BRILLO 0

#define PIN_ENC_S1 1
#define PIN_ENC_S2 3
#define PIN_ENC_SW 0

// Sensor Hall. Propuesta sin confirmar: GPIO4, que sale en el pin MODE del
// jumper MODE1. SIN el jumper puesto, porque su otro pin es GND. MODE1 no trae
// 3,3 V: se pueden tomar del conector de la pantalla o del encoder.
#ifndef PIN_HALL
#define PIN_HALL 4
#endif
#if PIN_HALL > 4
#error "PIN_HALL tiene que ser uno analogico del ADC1 del C3: GPIO0 a GPIO4"
#endif
#if PIN_HALL == PIN_ENC_S1 || PIN_HALL == PIN_ENC_S2 || PIN_HALL == PIN_ENC_SW
#error "PIN_HALL coincide con un pin del encoder"
#endif

#endif // CONFIG_H
