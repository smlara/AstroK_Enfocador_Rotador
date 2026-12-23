#include "TMC2226Manager.h"

TMC2226Manager::TMC2226Manager()
    : driver(&TMC_SERIAL_PORT, TMC_R_SENSE, TMC_ADDRESS)
{
}

void TMC2226Manager::begin(uint16_t current_ma, uint16_t microsteps, uint16_t hold_current_ma) {
    TMC_SERIAL_PORT.begin(115200, SERIAL_8N1, TMC_UART_RX, TMC_UART_TX);

    driver.begin();
    driver.toff(5);
    // Corriente definida solo por UART: si no, la escala el potenciometro.
    driver.I_scale_analog(false);

    if (hold_current_ma > current_ma) hold_current_ma = current_ma;
    if (hold_current_ma == 0) {
        driver.rms_current(current_ma, 0.0f);
        driver.ihold(0);
    } else {
        driver.iholddelay(10);
        driver.rms_current(current_ma, (float)hold_current_ma / (float)current_ma);
    }

    // TMCStepper pide 0 para paso entero, no 1.
    driver.microsteps(microsteps == 1 ? 0 : microsteps);

    driver.en_spreadCycle(false);   // stealthChop
    driver.pwm_autoscale(true);
}

String TMC2226Manager::getDiagnostics() {
    // Una lectura fallida por UART devuelve 0 en todos los bits, que se
    // interpretaria como "todo correcto". Por eso se comprueba CRCerror.
    uint32_t drvStatus = driver.DRV_STATUS();
    bool lecturaMala = driver.CRCerror;

    String s;
    s += "CS=";      s += String(driver.cs_actual());
    s += " STST=";   s += String(driver.stst() ? 1 : 0);
    s += " OT=";     s += String(driver.ot() ? 1 : 0);
    s += " OTPW=";   s += String(driver.otpw() ? 1 : 0);
    s += " OLA=";    s += String(driver.ola() ? 1 : 0);
    s += " OLB=";    s += String(driver.olb() ? 1 : 0);
    s += " S2G=";    s += String((driver.s2ga() || driver.s2gb()) ? 1 : 0);
    s += " UVCP=";   s += String(driver.uv_cp() ? 1 : 0);  // sin 12 V
    s += " IRUN=";   s += String(driver.irun());
    s += " IHOLD=";  s += String(driver.ihold());
    uint16_t mres = driver.microsteps();
    s += " MRES=";   s += String(mres == 0 ? 1 : mres);
    s += " RAW=";    s += String(drvStatus, HEX);
    if (lecturaMala) s += " (LECTURA UART DUDOSA)";
    return s;
}
