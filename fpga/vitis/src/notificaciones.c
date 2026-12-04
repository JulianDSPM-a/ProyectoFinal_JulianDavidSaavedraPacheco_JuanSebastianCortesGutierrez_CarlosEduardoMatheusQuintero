/* Observador: no modifica la FSM, el reloj PL ni los actuadores. */
#include "notificaciones.h"
#include <string.h>
static uint8_t cola[NOTIF_CAPACIDAD][NOTIF_TRAMA], actual[NOTIF_TRAMA];
static unsigned cabeza, cantidad, perdidas;
static uint32_t secuencia;
static EstadoDetector anterior;
static bool cerrado_antes, gas_antes, midiendo, urgente;
static uint64_t inicio_persistencia;
static void le32(uint8_t *p, uint32_t n) { for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(n>>(8*i)); }
uint16_t notificaciones_crc(const uint8_t *p, unsigned n) {
    uint16_t crc=0xFFFF;
    for(unsigned i=0;i<n;i++) { crc^=(uint16_t)p[i]<<8;
        for(unsigned b=0;b<8;b++) crc=(uint16_t)((crc&0x8000)?(crc<<1)^0x1021:crc<<1);
    } return crc;
}
static void sellar(uint8_t *p) { uint16_t c=notificaciones_crc(p,18); p[18]=(uint8_t)c; p[19]=(uint8_t)(c>>8); }
static bool evento(uint8_t codigo) {
    /* Bounded RAM: preserve queued alarms, count overflow explicitly. */
    if(cantidad==NOTIF_CAPACIDAD) { perdidas++; return false; }
    uint8_t *p=cola[(cabeza+cantidad)%NOTIF_CAPACIDAD];
    memcpy(p,actual,NOTIF_TRAMA); p[2]=codigo; le32(p+4,++secuencia); sellar(p); cantidad++;
    return true;
}
void notificaciones_iniciar(void) {
    cabeza=cantidad=perdidas=secuencia=0; anterior=ESPERA_HABILITACION;
    cerrado_antes=true; gas_antes=midiendo=urgente=false;
    memset(actual,0,sizeof actual);
}
void notificaciones_actualizar(uint64_t ms, unsigned nivel, bool gas, bool pir) {
    bool cerrado=!detector_abrir_valvula();
    bool corte=estado==CORTE_POR_GAS || estado==AVISO_REVISION;
    memset(actual,0,sizeof actual); actual[0]=0xA7; actual[1]=1;
    actual[3]=(gas?1:0)|(pir?2:0)|(presencia_reciente?4:0)|(cerrado?8:0)|
              (detector_rearme_listo(ms)?16:0);
    le32(actual+4,secuencia); le32(actual+8,(uint32_t)ms);
    actual[12]=(uint8_t)nivel; actual[13]=(uint8_t)estado;
    actual[14]=(uint8_t)detector_segundos_para_corte(ms);
    actual[15]=(uint8_t)(perdidas>255?255:perdidas);
    if(secuencia==0 && cantidad==0) evento(EVENTO_INICIO);
    if(corte && (!cerrado_antes || anterior==ESPERA_HABILITACION)) evento(EVENTO_CORTE);
    if(corte && gas) {
        if(!midiendo) { inicio_persistencia=ms; midiendo=true; }
        if(!urgente && ms-inicio_persistencia>=NOTIF_URGENTE_MS) urgente=evento(EVENTO_URGENTE);
    } else midiendo=false;
    if(corte && gas_antes && !gas) evento(EVENTO_GAS_DESPEJADO);
    if(estado==VIGILANCIA && anterior!=VIGILANCIA) {
        evento(anterior==ALERTA_CON_PRESENCIA?EVENTO_CANCELADA:EVENTO_REARME);
        urgente=false;
    }
    gas_antes=gas; cerrado_antes=cerrado; anterior=estado; sellar(actual);
}
bool notificaciones_pendiente(uint8_t p[NOTIF_TRAMA]) {
    if(!cantidad) return false;
    memcpy(p,cola[cabeza],NOTIF_TRAMA);
    return true;
}
void notificaciones_confirmar(uint32_t s) {
    if(!cantidad) return;
    uint8_t *p=cola[cabeza]; uint32_t n=0;
    for(unsigned i=0;i<4;i++) n|=(uint32_t)p[4+i]<<(8*i);
    if(n==s) { cabeza=(cabeza+1)%NOTIF_CAPACIDAD; cantidad--; }
}
void notificaciones_estado(uint8_t p[NOTIF_TRAMA]) { memcpy(p,actual,NOTIF_TRAMA); }
unsigned notificaciones_perdidas(void) { return perdidas; }
