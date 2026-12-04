#ifndef CONTROL_FUGAS_H
#define CONTROL_FUGAS_H
#include <stdbool.h>
#include <stdint.h>

#define ESPERA_CORTE_MS 15000U /* Solo maqueta */
#define SIN_GAS_PARA_CANCELAR_ALERTA_MS 4000U
#define MEMORIA_PIR_MS 30000U
#define CONFIRMAR_FIN_GAS_MS 500U
#define SIN_GAS_PARA_REARME_MS 5000U

typedef enum {
    ESPERA_HABILITACION, VIGILANCIA, ALERTA_CON_PRESENCIA,
    CORTE_POR_GAS, AVISO_REVISION
} EstadoDetector;

/* Variables compartidas de solo lectura para main y pantalla. */
extern EstadoDetector estado;
extern bool gas_confirmado;
extern bool presencia_reciente;

void detector_iniciar(void);
void detector_actualizar(uint64_t ahora, bool gas, bool pir, bool rearme);
bool detector_rearme_listo(uint64_t ahora);
bool detector_abrir_valvula(void);
bool detector_sonar_buzzer(uint64_t ahora);
unsigned detector_segundos_para_corte(uint64_t ahora);
unsigned detector_segundos_sin_pir(uint64_t ahora);
unsigned detector_segundos_sin_gas(uint64_t ahora);
#endif
