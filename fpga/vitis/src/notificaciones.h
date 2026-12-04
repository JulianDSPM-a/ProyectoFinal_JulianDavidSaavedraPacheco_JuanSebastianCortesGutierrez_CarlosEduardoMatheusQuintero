#ifndef NOTIFICACIONES_H
#define NOTIFICACIONES_H
#include <stdint.h>
#include <stdbool.h>
#include "control_fugas.h"
#define NOTIF_URGENTE_MS 30000U
#define NOTIF_CAPACIDAD 16U
#define NOTIF_TRAMA 20U
typedef enum { EVENTO_INICIO=1, EVENTO_CORTE=2, EVENTO_URGENTE=3,
    EVENTO_GAS_DESPEJADO=4, EVENTO_REARME=5, EVENTO_CANCELADA=6 } EventoCodigo;
void notificaciones_iniciar(void);
void notificaciones_actualizar(uint64_t ms, unsigned nivel, bool gas, bool pir);
bool notificaciones_pendiente(uint8_t trama[NOTIF_TRAMA]);
void notificaciones_confirmar(uint32_t secuencia);
void notificaciones_estado(uint8_t trama[NOTIF_TRAMA]);
unsigned notificaciones_perdidas(void);
uint16_t notificaciones_crc(const uint8_t *p, unsigned n);
#endif
