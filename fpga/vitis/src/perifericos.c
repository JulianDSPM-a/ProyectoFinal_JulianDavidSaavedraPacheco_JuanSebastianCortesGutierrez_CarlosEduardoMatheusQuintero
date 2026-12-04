#include "perifericos.h"
#include "xgpio.h"
#include "sleep.h"
#include "xgpiops.h"
#include "xil_io.h"
#include "xparameters.h"
#include "xsysmon_hw.h"

#define CANAL_ENTRADAS 1U
#define CANAL_SALIDAS  2U
#define BIT_MQ2        (1U << 0)
#define BIT_PIR        (1U << 1)
#define BIT_BUZZER     (1U << 0)
#define BIT_BOBINA     (1U << 1)
#define FONDO_ESCALA_MV     914U   /* Medir el divisor con 5,00 V en su entrada. */

#if defined(XPAR_XADC_WIZ_0_BASEADDR)
#define BASE_XADC XPAR_XADC_WIZ_0_BASEADDR
#elif defined(XPAR_XSYSMON_0_BASEADDR)
#define BASE_XADC XPAR_XSYSMON_0_BASEADDR
#else
#error "Revisa el XSA y la direccion del XADC Wizard en xparameters.h."
#endif

static XGpio gpio;
static XGpioPs gpio_ps;
enum { PIN_BTN4 = 50U, ANTIRREBOTE_MS = 30U };
static bool boton_estable;
static bool boton_muestra_previa;
static uint64_t boton_cambio_ms;

static int iniciar_boton(void)
{
    XGpioPs_Config *cfg = XGpioPs_LookupConfig(XPAR_XGPIOPS_0_BASEADDR);
    if (cfg == NULL || XGpioPs_CfgInitialize(&gpio_ps, cfg, cfg->BaseAddr) != XST_SUCCESS)
        return XST_FAILURE;
    XGpioPs_SetDirectionPin(&gpio_ps, PIN_BTN4, 0U);
    XGpioPs_SetOutputEnablePin(&gpio_ps, PIN_BTN4, 0U);

    /* MIO50 ya esta multiplexado como GPIO en el XSA. La placa lleva un
       pull-down externo. Quitar solo el pull-up interno del preset (UG585). */
    const UINTPTR slcr = XPAR_SLCR_BASEADDR;
    const UINTPTR mio50 = slcr + 0x700U + 4U * PIN_BTN4;
    const u32 pullup = 1U << 12;
    const u32 configuracion = Xil_In32(mio50);
    if ((configuracion & pullup) != 0U) {
        const bool protegido = (Xil_In32(slcr + 0x0CU) & 1U) != 0U;
        if (protegido) Xil_Out32(slcr + 0x08U, 0xDF0DU);
        Xil_Out32(mio50, configuracion & ~pullup);
        if (protegido) Xil_Out32(slcr + 0x04U, 0x767BU);
        if ((Xil_In32(mio50) & pullup) != 0U) return XST_FAILURE;
    }
    /* Exigir una liberacion estable antes de admitir la primera pulsacion. */
    boton_estable = true;
    boton_muestra_previa = true;
    boton_cambio_ms = 0;
    return XST_SUCCESS;
}

bool boton_rearme_pulsado(uint64_t ahora_ms)
{
    const bool presionado = XGpioPs_ReadPin(&gpio_ps, PIN_BTN4) != 0U;
    if (presionado != boton_muestra_previa) {
        boton_muestra_previa = presionado;
        boton_cambio_ms = ahora_ms;
    }
    if (presionado == boton_estable || ahora_ms - boton_cambio_ms < ANTIRREBOTE_MS)
        return false;
    boton_estable = presionado;
    return presionado;  /* Un evento al presionar, ninguno al sostener o soltar. */
}

int perifericos_iniciar(void)
{
    if (XGpio_Initialize(&gpio, XPAR_AXI_GPIO_GAS_BASEADDR) != XST_SUCCESS)
        return XST_FAILURE;
    XGpio_DiscreteWrite(&gpio, CANAL_SALIDAS, 0U);
    XGpio_SetDataDirection(&gpio, CANAL_SALIDAS, 0U);
    XGpio_SetDataDirection(&gpio, CANAL_ENTRADAS, BIT_MQ2 | BIT_PIR);
    return iniciar_boton();
}

void actuadores_escribir(bool buzzer, bool bobina)
{
    u32 bits = (buzzer ? BIT_BUZZER : 0U) | (bobina ? BIT_BOBINA : 0U);
    XGpio_DiscreteWrite(&gpio, CANAL_SALIDAS, bits);
}

static unsigned leer_adc(void)
{
    u32 registro = XSysMon_ReadReg(BASE_XADC, XSM_AUX14_OFFSET);
    return (registro >> 4) & 0x0FFFU;
}

unsigned mq2_nivel_relativo(unsigned adc)
{
    /* 1 LSB = 1000/4096 mV. Redondear solo al final. */
    const u32 denominador = 4096U * FONDO_ESCALA_MV;
    u32 nivel = (adc * 100000U + denominador / 2U) / denominador;
    return (nivel > 100U) ? 100U : nivel;
}

LecturaSensores sensores_leer(void)
{
    u32 bits = XGpio_DiscreteRead(&gpio, CANAL_ENTRADAS);
    LecturaSensores lectura = {
        .mq2_do = (bits & BIT_MQ2) != 0U,
        .movimiento = (bits & BIT_PIR) != 0U,
        .adc = leer_adc()
    };
    return lectura;
}

/* Nuevo AXI GPIO de 32 bits: lee milisegundos directamente de Verilog. */
#ifndef XPAR_AXI_GPIO_TIEMPO_BASEADDR
#error "Falta axi_gpio_tiempo en la plataforma XSA. Revise xparameters.h."
#endif
static XGpio gpio_tiempo;
static u32 origen_ms, previo_ms;
static bool tiempo_valido;

bool reloj_iniciar(void)
{
    if (XGpio_Initialize(&gpio_tiempo, XPAR_AXI_GPIO_TIEMPO_BASEADDR) != XST_SUCCESS)
        return false;
    XGpio_SetDataDirection(&gpio_tiempo, 1, 0xFFFFFFFFU);
    origen_ms = XGpio_DiscreteRead(&gpio_tiempo, 1);
    previo_ms = origen_ms;
    usleep(2000);
    /* Comprobar que el contador se mueve antes de habilitar el control. */
    tiempo_valido = XGpio_DiscreteRead(&gpio_tiempo, 1) > origen_ms;
    return tiempo_valido;
}

uint64_t tiempo_ms(void)
{
    u32 actual = XGpio_DiscreteRead(&gpio_tiempo, 1);
    /* El main deja al menos 10 ms entre lecturas. Repeticion o retroceso = fallo. */
    if (actual <= previo_ms) {
        tiempo_valido = false;
        return (uint64_t)(previo_ms - origen_ms);
    }
    previo_ms = actual;
    return (uint64_t)(actual - origen_ms);
}

bool reloj_ok(void)
{
    return tiempo_valido;
}
