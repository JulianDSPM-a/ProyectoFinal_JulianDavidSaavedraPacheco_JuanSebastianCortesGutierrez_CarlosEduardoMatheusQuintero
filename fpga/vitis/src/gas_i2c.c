#include "gas_i2c.h"
#include <string.h>

enum { CONSULTA_ESTADO = 0x10, CONSULTA_EVENTO = 0x11, SIGUIENTE_BLOQUE = 0x12,
       FIJAR_SESION = 0x20, CONFIRMAR_EVENTO = 0x21 };
static const uint8_t sesion_vacia[GAS_I2C_SESION];
static const uint8_t bloque_vacio[GAS_I2C_BLOQUE];

static bool crc_valido(const uint8_t *datos, unsigned longitud)
{
    uint16_t crc = notificaciones_crc(datos, longitud - 2);
    return datos[longitud - 2] == (uint8_t)crc && datos[longitud - 1] == (uint8_t)(crc >> 8);
}

void gas_i2c_comando(GasI2c *buzon, const uint8_t *comando, unsigned longitud)
{
    buzon->bloque_listo = false;
    if (!longitud) return;

    if (longitud == 2 && comando[0] == SIGUIENTE_BLOQUE) {
        if (buzon->respuesta_valida && comando[1] == buzon->respuesta[1]) {
            buzon->mitad = 1;
            buzon->bloque_listo = true;
        }
        return;
    }
    buzon->respuesta_valida = false;

    if (longitud == 2 && (comando[0] == CONSULTA_ESTADO || comando[0] == CONSULTA_EVENTO)) {
        const uint8_t *trama = comando[0] == CONSULTA_EVENTO ? buzon->evento : buzon->estado;
        uint8_t *r = buzon->respuesta;
        r[0] = comando[0];
        r[1] = comando[1];
        memcpy(r + 2, buzon->sesion, GAS_I2C_SESION);
        memcpy(r + 2 + GAS_I2C_SESION, trama, NOTIF_TRAMA);
        uint16_t crc = notificaciones_crc(r, 30);
        r[30] = (uint8_t)crc;
        r[31] = (uint8_t)(crc >> 8);
        buzon->mitad = 0;
        buzon->respuesta_valida = buzon->bloque_listo = true;
    } else if (longitud == 11 && comando[0] == FIJAR_SESION && crc_valido(comando, longitud)) {
        if (memcmp(buzon->sesion, sesion_vacia, GAS_I2C_SESION) == 0)
            memcpy(buzon->sesion, comando + 1, GAS_I2C_SESION);
    } else if (longitud == 15 && comando[0] == CONFIRMAR_EVENTO && crc_valido(comando, longitud)) {
        if (memcmp(buzon->sesion, sesion_vacia, GAS_I2C_SESION) == 0 ||
            memcmp(buzon->sesion, comando + 1, GAS_I2C_SESION) != 0) return;
        const uint8_t *seq = comando + 1 + GAS_I2C_SESION;
        buzon->ack = (uint32_t)seq[0] | ((uint32_t)seq[1] << 8) |
                     ((uint32_t)seq[2] << 16) | ((uint32_t)seq[3] << 24);
        buzon->ack_pendiente = true;
    }
}

const uint8_t *gas_i2c_bloque(const GasI2c *buzon)
{
    return buzon->bloque_listo ? buzon->respuesta + buzon->mitad * GAS_I2C_BLOQUE : bloque_vacio;
}
