#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "gas_i2c.h"

static void sellar(uint8_t *datos, unsigned longitud)
{
    uint16_t crc = notificaciones_crc(datos, longitud - 2);
    datos[longitud - 2] = (uint8_t)crc;
    datos[longitud - 1] = (uint8_t)(crc >> 8);
}

int main(void)
{
    GasI2c buzon = {0};
    uint8_t trama[32];
    uint8_t iniciar[11] = {0x20, 1, 2, 3, 4, 5, 6, 7, 8};
    const uint8_t consulta[] = {0x11, 23};
    const uint8_t segunda[] = {0x12, 23};
    const uint8_t atrasada[] = {0x12, 22};
    const uint8_t ceros[16] = {0};

    sellar(iniciar, sizeof iniciar);
    gas_i2c_comando(&buzon, iniciar, sizeof iniciar);
    iniciar[1] = 9;
    sellar(iniciar, sizeof iniciar);
    gas_i2c_comando(&buzon, iniciar, sizeof iniciar);
    assert(buzon.sesion[0] == 1);

    notificaciones_iniciar();
    detector_iniciar();
    notificaciones_actualizar(123, 42, false, false);
    assert(notificaciones_pendiente(buzon.evento));
    gas_i2c_comando(&buzon, consulta, sizeof consulta);
    memcpy(trama, gas_i2c_bloque(&buzon), 16);
    gas_i2c_comando(&buzon, atrasada, sizeof atrasada);
    assert(memcmp(gas_i2c_bloque(&buzon), ceros, 16) == 0);
    memset(buzon.evento, 0, sizeof buzon.evento);
    gas_i2c_comando(&buzon, segunda, sizeof segunda);
    memcpy(trama + 16, gas_i2c_bloque(&buzon), 16);
    assert(trama[0] == 0x11 && trama[1] == 23 && trama[2] == 1 && trama[12] == EVENTO_INICIO);
    assert(trama[22] == 42 && notificaciones_crc(trama, 30) == (trama[30] | trama[31] << 8));

    uint8_t ack[15] = {0x21, 9, 2, 3, 4, 5, 6, 7, 8, 1};
    sellar(ack, sizeof ack);
    gas_i2c_comando(&buzon, ack, sizeof ack);
    assert(!buzon.ack_pendiente);
    ack[1] = 1;
    gas_i2c_comando(&buzon, ack, sizeof ack);
    assert(!buzon.ack_pendiente);
    sellar(ack, sizeof ack);
    gas_i2c_comando(&buzon, ack, sizeof ack);
    assert(buzon.ack_pendiente && buzon.ack == 1);
    notificaciones_confirmar(buzon.ack);
    assert(!notificaciones_pendiente(buzon.evento));
    puts("PASS: consulta por bloques, instantánea, CRC, sesión y ACK");
}
