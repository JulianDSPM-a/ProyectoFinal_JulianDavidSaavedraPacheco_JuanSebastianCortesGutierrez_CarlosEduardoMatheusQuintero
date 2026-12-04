#ifndef PERIFERICOS_H
#define PERIFERICOS_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool mq2_do;
    bool movimiento;
    unsigned adc;
} LecturaSensores;

int perifericos_iniciar(void);
bool boton_rearme_pulsado(uint64_t ahora_ms);
LecturaSensores sensores_leer(void);
unsigned mq2_nivel_relativo(unsigned adc);
void actuadores_escribir(bool buzzer, bool bobina);
bool reloj_iniciar(void);
uint64_t tiempo_ms(void);
bool reloj_ok(void);
#endif
