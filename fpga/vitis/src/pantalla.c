#include "pantalla.h"
#include "oled.h"
#include "xil_printf.h"
#include <stdio.h>
#include <string.h>

enum { FILAS = 5, ANCHO_TEXTO = 22 };
enum { OLED_ESPERA_INICIAL_MS = 100, OLED_REINTENTO_MS = 2000 };
static char anterior[FILAS][ANCHO_TEXTO];

static bool pantalla_actualizar(unsigned nivel, uint64_t ahora)
{
    char cuenta[ANCHO_TEXTO], porcentaje[ANCHO_TEXTO];
    const char *fila[FILAS] = {"", "", "", "", porcentaje};
    static const unsigned pagina[FILAS] = {0, 2, 3, 5, 7};
    const bool listo = detector_rearme_listo(ahora);
    const char *aviso_corte = "ESPERE SIN GAS";
    if (listo) aviso_corte = "BTN4 PARA REARMAR";
    if (gas_confirmado) aviso_corte = "FUGA DE GAS";
    snprintf(porcentaje, sizeof porcentaje, "MQ-2 RELATIVO %u%%", nivel);

    switch (estado) {
    case ESPERA_HABILITACION:
        fila[0] = "INICIO";
        fila[1] = "VALVULA CERRADA";
        fila[3] = listo ? "BTN4 PARA HABILITAR" : "ESPERE 5 S SIN GAS";
        break;
    case VIGILANCIA:
        fila[0] = "VIGILANCIA";
        fila[1] = "VALVULA ABIERTA";
        fila[3] = presencia_reciente ? "MOVIMIENTO RECIENTE" : "SIN MOV. RECIENTE";
        break;
    case ALERTA_CON_PRESENCIA:
        fila[0] = "ADVERTENCIA";
        fila[1] = "FUGA DE GAS";
        snprintf(cuenta, sizeof cuenta, "CIERRE EN %u S", detector_segundos_para_corte(ahora));
        fila[3] = cuenta;
        break;
    case CORTE_POR_GAS:
        fila[0] = "VALVULA CERRADA";
        fila[1] = "CORTE POR GAS";
        fila[3] = aviso_corte;
        break;
    case AVISO_REVISION:
        fila[0] = "VALVULA CERRADA";
        fila[1] = "POR DETECCION DE GAS";
        fila[2] = "REVISE LA RED";
        fila[3] = aviso_corte;
        break;
    }

    /* Una fila modificada por vuelta para volver a muestrear entre escrituras. */
    for (unsigned i = 0; i < FILAS; ++i) {
        if (strcmp(fila[i], anterior[i]) == 0) continue;
        if (oled_linea(pagina[i], fila[i]) != 0) return false;
        strcpy(anterior[i], fila[i]); /* oled_linea valida el limite de 21 caracteres. */
        break;
    }
    return true;
}

void pantalla_servir(unsigned nivel, uint64_t ahora)
{
    static unsigned paso;
    static uint64_t proximo_intento = OLED_ESPERA_INICIAL_MS;
    static bool fallo_informado;

    if (ahora < proximo_intento) return;
    if (paso == OLED_PASOS_INICIO) {
        if (pantalla_actualizar(nivel, ahora)) return;
    } else if (oled_iniciar_paso(paso) == 0) {
        if (++paso == OLED_PASOS_INICIO) {
            memset(anterior, 0, sizeof anterior);
            if (fallo_informado) xil_printf("OLED recuperada.\r\n");
            else xil_printf("OLED lista.\r\n");
            fallo_informado = false;
        }
        return;
    }

    paso = 0;
    proximo_intento = ahora + OLED_REINTENTO_MS;
    if (!fallo_informado) xil_printf("OLED sin respuesta. Control activo. Reintentando.\r\n");
    fallo_informado = true;
}
