#ifndef GAS_I2C_H
#define GAS_I2C_H

#include "notificaciones.h"

enum { GAS_I2C_DIRECCION = 0x42, GAS_I2C_BLOQUE = 16, GAS_I2C_SESION = 8 };

typedef struct {
    uint8_t estado[NOTIF_TRAMA];
    uint8_t evento[NOTIF_TRAMA];
    uint8_t sesion[GAS_I2C_SESION];
    uint8_t respuesta[2 * GAS_I2C_BLOQUE];
    uint8_t mitad;
    bool respuesta_valida;
    bool bloque_listo;
    bool ack_pendiente;
    uint32_t ack;
} GasI2c;

void gas_i2c_comando(GasI2c *buzon, const uint8_t *comando, unsigned longitud);
const uint8_t *gas_i2c_bloque(const GasI2c *buzon);

#endif
