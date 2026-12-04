#include "control_fugas.h"

/* Una sola maquina de estados: no necesitamos estructuras ni punteros. */
EstadoDetector estado;
bool gas_confirmado, presencia_reciente;
static bool hubo_movimiento, pir_anterior, midiendo_sin_gas;
static uint64_t inicio_alerta, inicio_corte, ultimo_pir, inicio_sin_gas, inicio_patron;

void detector_iniciar(void)
{
    estado = ESPERA_HABILITACION;
    gas_confirmado = presencia_reciente = false;
    hubo_movimiento = pir_anterior = midiendo_sin_gas = false;
    inicio_alerta = inicio_corte = ultimo_pir = inicio_sin_gas = inicio_patron = 0;
}

static void cortar(uint64_t ahora)
{
    estado = CORTE_POR_GAS;
    inicio_corte = ahora;
}

/* Gas: deteccion inmediata, desaparicion confirmada en 500 ms. */
static void actualizar_gas(uint64_t ahora, bool gas)
{
    if (gas) {
        if (!gas_confirmado) inicio_patron = ahora;
        gas_confirmado = true;
        midiendo_sin_gas = false;
    } else {
        if (!midiendo_sin_gas) {
            inicio_sin_gas = ahora;
            midiendo_sin_gas = true;
        }
        if (ahora - inicio_sin_gas >= CONFIRMAR_FIN_GAS_MS)
            gas_confirmado = false;
    }
}

bool detector_rearme_listo(uint64_t ahora)
{
    if (!midiendo_sin_gas || gas_confirmado) return false;
    if (ahora - inicio_sin_gas < SIN_GAS_PARA_REARME_MS) return false;
    if (estado == CORTE_POR_GAS || estado == AVISO_REVISION) {
        if (ahora - inicio_corte < SIN_GAS_PARA_REARME_MS) return false;
    }
    return true;
}

void detector_actualizar(uint64_t ahora, bool gas, bool pir, bool rearme)
{
    /* Memoria del PIR y deteccion de flanco de subida. */
    bool nuevo_movimiento = pir && !pir_anterior;
    pir_anterior = pir;
    if (pir) {
        ultimo_pir = ahora;
        hubo_movimiento = true;
    }
    presencia_reciente = hubo_movimiento && ahora - ultimo_pir < MEMORIA_PIR_MS;

    actualizar_gas(ahora, gas);
    bool permitido = rearme && detector_rearme_listo(ahora);

    /* Maquina de estados de la maqueta. */
    switch (estado) {
    case ESPERA_HABILITACION:
        if (gas) cortar(ahora);
        else if (permitido) estado = VIGILANCIA;
        break;

    case VIGILANCIA:
        if (gas) {
            if (presencia_reciente) {
                inicio_alerta = ahora;
                estado = ALERTA_CON_PRESENCIA;
            } else cortar(ahora);
        }
        break;

    case ALERTA_CON_PRESENCIA:
        if (!presencia_reciente || ahora - inicio_alerta >= ESPERA_CORTE_MS)
            cortar(ahora);
        else if (!gas && ahora - inicio_sin_gas >= SIN_GAS_PARA_CANCELAR_ALERTA_MS)
            estado = VIGILANCIA;
        break;

    case CORTE_POR_GAS:
        if (nuevo_movimiento) estado = AVISO_REVISION;
        else if (permitido) estado = VIGILANCIA;
        break;

    case AVISO_REVISION:
        if (permitido) estado = VIGILANCIA;
        break;
    }
}

bool detector_abrir_valvula(void)
{
    return estado == VIGILANCIA || estado == ALERTA_CON_PRESENCIA;
}

bool detector_sonar_buzzer(uint64_t ahora)
{
    /* 15 pasos de 100 ms: bip, bip, biiip, silencio. */
    const bool patron[15] = {1,0,1,0,1,1,1,1,0,0,0,0,0,0,0};
    if (!gas_confirmado && estado != ALERTA_CON_PRESENCIA) return false;
    unsigned posicion = (unsigned)(((ahora - inicio_patron) / 100) % 15);
    return patron[posicion];
}

unsigned detector_segundos_para_corte(uint64_t ahora)
{
    if (estado != ALERTA_CON_PRESENCIA) return 0;
    uint64_t transcurrido = ahora - inicio_alerta;
    if (transcurrido >= ESPERA_CORTE_MS) return 0;
    return (unsigned)((ESPERA_CORTE_MS - transcurrido + 999) / 1000);
}

/* Diagnostico UART. No interviene en las decisiones. */
unsigned detector_segundos_sin_pir(uint64_t ahora)
{
    if (!hubo_movimiento) return 999;
    return (unsigned)((ahora - ultimo_pir) / 1000);
}
unsigned detector_segundos_sin_gas(uint64_t ahora)
{
    if (!midiendo_sin_gas) return 0;
    return (unsigned)((ahora - inicio_sin_gas) / 1000);
}
