// Pruebas de la lógica de posición con señal simulada:  pio test -e native
#include <unity.h>
#include "SimRueda.h"

// 100 pasos son 0,2 grados de disco (unos 0,25 mm en el borde).
#define TOLERANCIA 100

static void comprobarEn(SimRueda &s, int filtro) {
    TEST_ASSERT_EQUAL_INT(ERROR_NINGUNO, s.rueda.error());
    TEST_ASSERT_EQUAL_INT(RUEDA_REPOSO, s.rueda.estado());
    TEST_ASSERT_EQUAL_INT(filtro, s.rueda.filtroActual());
    TEST_ASSERT_EQUAL_INT(filtro, s.filtroReal());
    TEST_ASSERT_TRUE_MESSAGE(fabs(s.errorPasos()) < TOLERANCIA, "mal centrado");
}

void setUp() {}
void tearDown() {}

void test_busca_el_1_desde_cualquier_sitio() {
    // Cada 3 grados, para caer también encima y en los bordes de los imanes.
    for (int g = 0; g < 360; g += 3) {
        SimRueda s(g / 72.0 * P);
        s.semilla = g + 1;
        TEST_ASSERT_TRUE(s.buscar());
        comprobarEn(s, 1);
    }
}

void test_encender_encima_del_borde_de_un_iman() {
    for (int im = 0; im < NUM_FILTROS; im++)
        for (int d = -2500; d <= 2500; d += 100) {
            SimRueda s(im * (double)P + d);
            TEST_ASSERT_TRUE(s.buscar());
            comprobarEn(s, 1);
        }
}

void test_de_cada_filtro_a_cada_filtro() {
    for (int a = 1; a <= NUM_FILTROS; a++)
        for (int b = 1; b <= NUM_FILTROS; b++) {
            SimRueda s(1.4 * P);
            TEST_ASSERT_TRUE(s.buscar());
            TEST_ASSERT_TRUE(s.irA(a));
            comprobarEn(s, a);
            TEST_ASSERT_TRUE(s.irA(b));
            comprobarEn(s, b);
        }
}

void test_va_por_el_camino_corto() {
    SimRueda s(0.5 * P);
    s.buscar();
    s.recorrido = 0;
    s.irA(5); // un filtro hacia atrás, no cuatro hacia delante
    comprobarEn(s, 5);
    TEST_ASSERT_TRUE(s.recorrido < 1.6 * P);
}

void test_muchos_cambios_seguidos_no_acumulan_error() {
    SimRueda s(2.2 * P);
    s.buscar();
    for (int i = 0; i < 60; i++) {
        int f = 1 + (i * 7 + i / 5) % NUM_FILTROS;
        TEST_ASSERT_TRUE(s.irA(f));
        comprobarEn(s, f);
    }
}

void test_ir_a_un_filtro_sin_referencia_la_busca_antes() {
    SimRueda s(3.3 * P);
    TEST_ASSERT_TRUE(s.irA(4));
    comprobarEn(s, 4);
}

void test_corrige_si_el_rodillo_patina() {
    // Pierde el 5, 15 y 25 % del giro durante todo el viaje.
    for (int pct = 5; pct <= 25; pct += 10)
        for (int f = 2; f <= NUM_FILTROS; f++) {
            SimRueda s(0.6 * P);
            s.buscar();
            s.patina = pct / 100.0;
            TEST_ASSERT_TRUE(s.irA(f));
            TEST_ASSERT_EQUAL_INT(ERROR_NINGUNO, s.rueda.error());
            TEST_ASSERT_EQUAL_INT(f, s.rueda.filtroActual());
            TEST_ASSERT_EQUAL_INT(f, s.filtroReal());
            // Patinando también al centrar, el error crece con lo que patina.
            TEST_ASSERT_TRUE(fabs(s.errorPasos()) < 600);
        }
}

void test_patinazo_puntual_en_cualquier_momento() {
    // 5 s sin arrastrar (un tercio de filtro) en distintos momentos.
    for (int f = 2; f <= NUM_FILTROS; f++)
        for (int t = 0; t < 34000; t += 1000) {
            SimRueda s(0.6 * P);
            s.buscar();
            s.rueda.irA(f, lround(s.motor));
            for (int i = 0; i < t && s.rueda.enMovimiento(); i++) s.tick();
            if (!s.rueda.enMovimiento()) break;
            s.patina = 1;
            s.correr(5000);
            s.patina = 0;
            TEST_ASSERT_TRUE(s.esperar());
            TEST_ASSERT_EQUAL_INT(ERROR_NINGUNO, s.rueda.error());
            TEST_ASSERT_EQUAL_INT(f, s.rueda.filtroActual());
            TEST_ASSERT_EQUAL_INT(f, s.filtroReal());
            // Si patina justo en el centrado final, lo único que lo delata es
            // que la señal baje del 80 % del pico. Con esta campana eso son
            // ~670 pasos (1,3 grados): por debajo no se entera.
            TEST_ASSERT_TRUE(fabs(s.errorPasos()) < 750);
        }
}

void test_pasos_por_filtro_mal_calibrados() {
    // Un anillo o unas juntas algo mayores o menores de lo previsto.
    for (int pct = -10; pct <= 10; pct += 5) {
        SimRueda s(0.3 * P);
        s.pasosReales = P * (1 + pct / 100.0);
        s.disco = 0.3 * s.pasosReales;
        TEST_ASSERT_TRUE(s.buscar());
        comprobarEn(s, 1);
        for (int f = NUM_FILTROS; f >= 1; f--) {
            TEST_ASSERT_TRUE(s.irA(f));
            comprobarEn(s, f);
        }
        s.irA(3); // dos hacia delante: el segundo intervalo se mide entero
        TEST_ASSERT_INT_WITHIN(200, (long)s.pasosReales, s.rueda.pasosEntreImanes());
    }
}

void test_disco_atascado_para_y_avisa() {
    SimRueda s(0.5 * P);
    s.buscar();
    s.patina = 1;
    s.recorrido = 0;
    TEST_ASSERT_TRUE(s.irA(3));
    TEST_ASSERT_EQUAL_INT(RUEDA_ERROR, s.rueda.estado());
    TEST_ASSERT_EQUAL_INT(ERROR_SIN_IMAN, s.rueda.error());
    TEST_ASSERT_EQUAL_INT(0, s.rueda.filtroActual());
    TEST_ASSERT_TRUE(s.recorrido < 1.6 * P);
    // Y se queda quieto.
    s.correr(3000);
    double antes = s.motor;
    s.correr(2000);
    TEST_ASSERT_TRUE(s.motor == antes);
    // Al soltarse, otra orden lo recupera.
    s.patina = 0;
    TEST_ASSERT_TRUE(s.irA(3));
    comprobarEn(s, 3);
}

void test_atascado_al_encender() {
    SimRueda s(0.5 * P);
    s.patina = 1;
    s.buscar();
    TEST_ASSERT_EQUAL_INT(ERROR_SIN_IMAN, s.rueda.error());
}

void test_falta_un_iman() {
    SimRueda s(0.5 * P);
    s.buscar();
    s.hayIman[2] = false;
    s.irA(3);
    TEST_ASSERT_EQUAL_INT(ERROR_SIN_IMAN, s.rueda.error());
}

void test_sin_iman_invertido() {
    SimRueda s(0.5 * P);
    s.todosIguales = true;
    s.buscar();
    TEST_ASSERT_EQUAL_INT(ERROR_SIN_REFERENCIA, s.rueda.error());
}

void test_sensor_suelto() {
    SimRueda s(0.5 * P);
    s.sensorSuelto = true;
    s.buscar();
    TEST_ASSERT_EQUAL_INT(ERROR_SENSOR, s.rueda.error());
    TEST_ASSERT_TRUE(s.recorrido < 0.1 * P);
}

void test_parar_a_medias_y_seguir() {
    for (int t = 500; t < 34000; t += 700) {
        SimRueda s(0.6 * P);
        s.buscar();
        s.rueda.irA(3, lround(s.motor));
        for (int i = 0; i < t && s.rueda.enMovimiento(); i++) s.tick();
        s.rueda.parar();
        TEST_ASSERT_FALSE(s.rueda.enMovimiento());
        s.correr(3000); // frena con su rampa
        double antes = s.motor;
        s.correr(100);
        TEST_ASSERT_TRUE(s.motor == antes);
        TEST_ASSERT_TRUE(s.irA(5));
        comprobarEn(s, 5);
    }
}

void test_cambiar_de_idea_en_marcha() {
    for (int t = 500; t < 34000; t += 700) {
        SimRueda s(0.6 * P);
        s.buscar();
        s.rueda.irA(4, lround(s.motor));
        s.correr(t);
        TEST_ASSERT_TRUE(s.irA(2));
        comprobarEn(s, 2);
    }
}

void test_rueda_girada_a_mano() {
    SimRueda s(0.6 * P);
    s.buscar();
    s.irA(2);
    s.disco += 0.7 * P;
    s.correr(1000);
    TEST_ASSERT_EQUAL_INT(0, s.rueda.filtroActual());
    TEST_ASSERT_TRUE(s.irA(4));
    comprobarEn(s, 4);
}

void test_referencia_equivocada_la_corrige_el_iman_1() {
    // Giran la rueda justo un filtro sin que el equipo lo note.
    SimRueda s(0.6 * P);
    s.buscar();
    s.irA(3);
    s.disco += P;
    TEST_ASSERT_TRUE(s.irA(1)); // de paso ve un imán que no es el que toca
    comprobarEn(s, 1);
    TEST_ASSERT_TRUE(s.rueda.correcciones() > 0);
}

void test_ruido_reposo_desviado_y_pico_saturado() {
    SimRueda s(2.7 * P);
    s.ruidoMv = 60;
    s.reposoMv = 1730;  // sensor o ADC descentrados
    s.picoMv = 1100;    // los de arriba saturan en 2500 mV
    TEST_ASSERT_TRUE(s.buscar());
    for (int f = 1; f <= NUM_FILTROS; f++) {
        TEST_ASSERT_TRUE(s.irA(f));
        comprobarEn(s, f);
    }
}

void test_polaridad_al_reves() {
    // Todos los imanes pegados con la otra cara: basta con iman1Baja = false.
    ParametrosRueda p = parametrosPrueba();
    p.iman1Baja = false;
    SimRueda s(1.5 * P, p);
    s.picoMv = -600;
    TEST_ASSERT_TRUE(s.buscar());
    comprobarEn(s, 1);
}

void test_filtro_inexistente() {
    SimRueda s(0);
    TEST_ASSERT_FALSE(s.rueda.irA(0, 0));
    TEST_ASSERT_FALSE(s.rueda.irA(6, 0));
    TEST_ASSERT_FALSE(s.rueda.enMovimiento());
}

void test_movimiento_manual() {
    SimRueda s(0.6 * P);
    s.buscar();
    double antes = s.motor;
    s.rueda.moverManual(-5000, lround(s.motor));
    TEST_ASSERT_TRUE(s.esperar());
    TEST_ASSERT_TRUE(fabs(s.motor - (antes - 5000)) < 1);
    TEST_ASSERT_EQUAL_INT(0, s.rueda.filtroActual());
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_busca_el_1_desde_cualquier_sitio);
    RUN_TEST(test_encender_encima_del_borde_de_un_iman);
    RUN_TEST(test_de_cada_filtro_a_cada_filtro);
    RUN_TEST(test_va_por_el_camino_corto);
    RUN_TEST(test_muchos_cambios_seguidos_no_acumulan_error);
    RUN_TEST(test_ir_a_un_filtro_sin_referencia_la_busca_antes);
    RUN_TEST(test_corrige_si_el_rodillo_patina);
    RUN_TEST(test_patinazo_puntual_en_cualquier_momento);
    RUN_TEST(test_pasos_por_filtro_mal_calibrados);
    RUN_TEST(test_disco_atascado_para_y_avisa);
    RUN_TEST(test_atascado_al_encender);
    RUN_TEST(test_falta_un_iman);
    RUN_TEST(test_sin_iman_invertido);
    RUN_TEST(test_sensor_suelto);
    RUN_TEST(test_parar_a_medias_y_seguir);
    RUN_TEST(test_cambiar_de_idea_en_marcha);
    RUN_TEST(test_rueda_girada_a_mano);
    RUN_TEST(test_referencia_equivocada_la_corrige_el_iman_1);
    RUN_TEST(test_ruido_reposo_desviado_y_pico_saturado);
    RUN_TEST(test_polaridad_al_reves);
    RUN_TEST(test_filtro_inexistente);
    RUN_TEST(test_movimiento_manual);
    return UNITY_END();
}
