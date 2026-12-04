#include <assert.h>
#include <stdio.h>
#include "control_fugas.h"
#include "notificaciones.h"
static uint8_t frame[NOTIF_TRAMA];
static unsigned counts[7];
static void update(uint64_t t, bool gas, bool pir, bool button) {
    detector_actualizar(t,gas,pir,button);
    notificaciones_actualizar(t,42,gas_confirmado,pir);
    while(notificaciones_pendiente(frame)) {
        assert(notificaciones_crc(frame,18)==(frame[18]|frame[19]<<8));
        counts[frame[2]]++;
        uint32_t seq=0;for(unsigned i=0;i<4;i++)seq|=(uint32_t)frame[4+i]<<(i*8);
        notificaciones_confirmar(seq);
    }
}
static void start(void) {
    for(unsigned i=0;i<7;i++)counts[i]=0;
    detector_iniciar();notificaciones_iniciar();update(0,false,false,false);
    update(5000,false,false,true);assert(estado==VIGILANCIA);
}
int main(void) {
    assert(ESPERA_CORTE_MS==15000U && MEMORIA_PIR_MS==30000U);
    start();update(6000,true,false,false);
    assert(estado==CORTE_POR_GAS && counts[EVENTO_CORTE]==1);
    update(35999,true,false,false);assert(counts[EVENTO_URGENTE]==0);
    update(36000,true,false,false);assert(counts[EVENTO_URGENTE]==1);
    update(90000,true,false,false);assert(counts[EVENTO_URGENTE]==1);
    update(91000,false,false,false);update(91500,false,false,false);
    assert(counts[EVENTO_GAS_DESPEJADO]==1 && !detector_abrir_valvula());
    update(96000,false,false,true);assert(detector_abrir_valvula());
    start();update(6000,true,true,false);assert(estado==ALERTA_CON_PRESENCIA);
    update(20999,true,false,false);assert(detector_abrir_valvula());
    update(21000,true,false,false);assert(!detector_abrir_valvula());
    update(51000,true,false,false);assert(counts[EVENTO_URGENTE]==1);
    start();update(6000,true,true,false);update(7000,false,false,false);update(11000,false,false,false);
    assert(estado==VIGILANCIA && counts[EVENTO_CANCELADA]==1 && counts[EVENTO_CORTE]==0);
    start();update(6000,true,false,false);update(20000,false,false,false);update(20500,false,false,false);
    update(22000,true,false,false);update(51999,true,false,false);assert(!counts[EVENTO_URGENTE]);
    update(52000,true,false,false);assert(counts[EVENTO_URGENTE]==1);
    /* Wrong application ACK must not discard an event. */
    detector_iniciar();notificaciones_iniciar();notificaciones_actualizar(0,0,false,false);
    notificaciones_confirmar(999);assert(notificaciones_pendiente(frame));
    notificaciones_confirmar(1);assert(!notificaciones_pendiente(frame));
    puts("PASS: immediate closure, unchanged 15/30 s timing, urgent at 30 s, clear/rearm, cancel, persistence reset, CRC and ACK");
}
