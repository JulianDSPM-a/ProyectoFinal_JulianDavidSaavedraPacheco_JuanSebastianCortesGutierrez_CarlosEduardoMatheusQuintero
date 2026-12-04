#include <assert.h>
#include <string.h>
#include "pantalla.h"
#include "oled.h"
#include "xil_printf.h"

EstadoDetector estado = VIGILANCIA;
bool gas_confirmado, presencia_reciente;
static unsigned pasos, lineas, fallos, recuperaciones;
static bool falla_inicio = true, falla_linea;
static char ultima_linea[22];

bool detector_rearme_listo(uint64_t ahora) { (void)ahora; return true; }
unsigned detector_segundos_para_corte(uint64_t ahora) { (void)ahora; return 0; }

void xil_printf(const char8 *mensaje, ...)
{
    if (strstr(mensaje, "sin respuesta")) ++fallos;
    if (strstr(mensaje, "recuperada")) ++recuperaciones;
}

int oled_iniciar_paso(unsigned paso)
{
    assert(paso < OLED_PASOS_INICIO);
    ++pasos;
    return falla_inicio ? 1 : 0;
}

int oled_linea(unsigned pagina, const char *texto)
{
    assert(pagina < 8);
    ++lineas;
    strcpy(ultima_linea, texto);
    return falla_linea ? 1 : 0;
}

int main(void)
{
    pantalla_servir(0, 99);
    assert(pasos == 0);
    pantalla_servir(0, 100);
    pantalla_servir(0, 2099);
    assert(pasos == 1 && fallos == 1);

    falla_inicio = false;
    for (unsigned i = 0; i < OLED_PASOS_INICIO; ++i)
        pantalla_servir(0, 2100 + 10 * i);
    assert(pasos == 1 + OLED_PASOS_INICIO && recuperaciones == 1);
    for (unsigned i = 0; i < 5; ++i) pantalla_servir(0, 2300 + 10 * i);
    assert(strcmp(ultima_linea, "MQ-2 RELATIVO 0%") == 0);

    falla_linea = true;
    pantalla_servir(5, 2400);
    pantalla_servir(5, 4399);
    assert(fallos == 2 && pasos == 1 + OLED_PASOS_INICIO);
    falla_linea = false;
    for (unsigned i = 0; i < OLED_PASOS_INICIO; ++i)
        pantalla_servir(5, 4400 + 10 * i);
    assert(recuperaciones == 2);
    unsigned previas = lineas;
    for (unsigned i = 0; i < 5; ++i) pantalla_servir(5, 4600 + 10 * i);
    assert(lineas > previas + 1 && strcmp(ultima_linea, "MQ-2 RELATIVO 5%") == 0);
    return 0;
}
