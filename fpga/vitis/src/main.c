/* Detector de gas - PS Cortex-A9 + temporizador Verilog en PL. */
#include "control_fugas.h"
#include "pantalla.h"
#include "perifericos.h"
#include "sleep.h"
#include "xil_printf.h"
#include "xstatus.h"
#include "notificaciones.h"
#include "esp32_enlace.h"

/* Mensajes de diagnostico; no intervienen en el control. */
static void informar(LecturaSensores s, uint64_t ahora, bool gas, bool rearme, unsigned nivel)
{
    static const char *nombres[] = {
        "ESPERA HABILITACION", "VIGILANCIA", "ALERTA CON PRESENCIA",
        "CORTE POR GAS", "AVISO REVISION"
    };
    static int anterior = -1;
    static uint64_t ultima_telemetria = 0;
    if ((int)estado != anterior) {
        xil_printf("ESTADO: %s | PIR=%d DO=%d MQ2=%d%% T=%u s\r\n",
                   nombres[estado], (int)s.movimiento, (int)s.mq2_do,
                   (int)nivel, (unsigned)(ahora / 1000));
        anterior = (int)estado;
    } else if (rearme && !detector_abrir_valvula()) {
        xil_printf("REARME NO PERMITIDO: revise gas y tiempos.\r\n");
    }
    if (ahora - ultima_telemetria >= 1000) {
        ultima_telemetria = ahora;
        xil_printf("T=%u s PIR=%d sinPIR=%u s reciente=%d DO=%d gas=%d sinGas=%u s listo=%d alerta=%u s\r\n",
                   (unsigned)(ahora / 1000), (int)s.movimiento,
                   detector_segundos_sin_pir(ahora), (int)presencia_reciente,
                   (int)s.mq2_do, (int)gas, detector_segundos_sin_gas(ahora),
                   (int)detector_rearme_listo(ahora), detector_segundos_para_corte(ahora));
    }
}

int main(void)
{
    detector_iniciar();
    if (perifericos_iniciar() != XST_SUCCESS) {
        xil_printf("Error GPIO o BTN4\r\n");
        return XST_FAILURE;
    }
    if (!reloj_iniciar()) {
        actuadores_escribir(true, false);
        xil_printf("Error temporizador PL. Valvula cerrada.\r\n");
        return XST_FAILURE;
    }
    notificaciones_iniciar();
    bool esp32_disponible = esp32_enlace_iniciar();
    if (!esp32_disponible) xil_printf("I2C1 no disponible. Control local activo.\r\n");
    else xil_printf("I2C1 destino 0x42. La ESP32 inicia las consultas.\r\n");
    xil_printf("Reloj PL en ms. Verifique T con cronometro.\r\n");
    xil_printf("Pulse BTN4 DESPUES de 5 s continuos sin gas.\r\n");

    while (true) {
        // 1. Leer entradas y tiempo.
        LecturaSensores sensores = sensores_leer();
        uint64_t ahora = tiempo_ms();
        if (!reloj_ok()) {
            actuadores_escribir(true, false);
            xil_printf("FALLO RELOJ: VALVULA CERRADA. Reinicie y revise plataforma.\r\n");
            return XST_FAILURE;
        }
        bool gas = !sensores.mq2_do; // DO activo en bajo
        bool rearme = boton_rearme_pulsado(ahora);

        // 2. Tomar decisiones.
        detector_actualizar(ahora, gas, sensores.movimiento, rearme);

        // 3. Aplicar decisiones al hardware.
        bool buzzer = detector_sonar_buzzer(ahora);
        bool valvula = detector_abrir_valvula();
        actuadores_escribir(buzzer, valvula);

        // 4. Mostrar informacion.
        unsigned nivel = mq2_nivel_relativo(sensores.adc);
        notificaciones_actualizar(ahora, nivel, gas_confirmado, sensores.movimiento);
        if (esp32_disponible) esp32_enlace_servir();
        informar(sensores, ahora, gas, rearme, nivel);
        pantalla_servir(nivel, ahora);
        usleep(10000); // 10 ms entre vueltas; NO es la base de tiempo.
    }
}
