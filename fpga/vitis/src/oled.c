#include "oled.h"
#include "xparameters.h"
#include "xiicps.h"
#include "xil_io.h"
#include "sleep.h"
#include <string.h>

#define ID_I2C XPAR_XIICPS_0_BASEADDR
#define DIRECCION_OLED      0x3CU  /* Direccion I2C de 7 bits; otra opcion es 0x3D. */
#define ANCHO_OLED          128U

static XIicPs i2c;

/* Cada columna contiene 7 pixeles. Los caracteres sin definir quedan en blanco. */
static const u8 fuente['Z' - ' ' + 1][5] = {
    ['%' - ' '] = {0x23,0x13,0x08,0x64,0x62},
    ['-' - ' '] = {0x08,0x08,0x08,0x08,0x08},
    ['0' - ' '] = {0x3e,0x51,0x49,0x45,0x3e},
    ['1' - ' '] = {0x00,0x42,0x7f,0x40,0x00},
    ['2' - ' '] = {0x42,0x61,0x51,0x49,0x46},
    ['3' - ' '] = {0x22,0x41,0x49,0x49,0x36},
    ['4' - ' '] = {0x18,0x14,0x12,0x7f,0x10},
    ['5' - ' '] = {0x2f,0x49,0x49,0x49,0x31},
    ['6' - ' '] = {0x3e,0x49,0x49,0x49,0x32},
    ['7' - ' '] = {0x01,0x71,0x09,0x05,0x03},
    ['8' - ' '] = {0x36,0x49,0x49,0x49,0x36},
    ['9' - ' '] = {0x26,0x49,0x49,0x49,0x3e},
    ['.' - ' '] = {0x00,0x60,0x60,0x00,0x00},
    ['B' - ' '] = {0x7f,0x49,0x49,0x49,0x36},
    ['A' - ' '] = {0x7e,0x09,0x09,0x09,0x7e},
    ['C' - ' '] = {0x3e,0x41,0x41,0x41,0x22},
    ['D' - ' '] = {0x7f,0x41,0x41,0x22,0x1c},
    ['E' - ' '] = {0x7f,0x49,0x49,0x49,0x41},
    ['F' - ' '] = {0x7f,0x09,0x09,0x09,0x01},
    ['G' - ' '] = {0x3e,0x41,0x49,0x49,0x7a},
    ['H' - ' '] = {0x7f,0x08,0x08,0x08,0x7f},
    ['I' - ' '] = {0x00,0x41,0x7f,0x41,0x00},
    ['L' - ' '] = {0x7f,0x40,0x40,0x40,0x40},
    ['M' - ' '] = {0x7f,0x02,0x0c,0x02,0x7f},
    ['N' - ' '] = {0x7f,0x02,0x0c,0x10,0x7f},
    ['O' - ' '] = {0x3e,0x41,0x41,0x41,0x3e},
    ['P' - ' '] = {0x7f,0x09,0x09,0x09,0x06},
    ['Q' - ' '] = {0x3e,0x41,0x51,0x21,0x5e},
    ['R' - ' '] = {0x7f,0x09,0x19,0x29,0x46},
    ['S' - ' '] = {0x26,0x49,0x49,0x49,0x32},
    ['T' - ' '] = {0x01,0x01,0x7f,0x01,0x01},
    ['U' - ' '] = {0x3f,0x40,0x40,0x40,0x3f},
    ['V' - ' '] = {0x1f,0x20,0x40,0x20,0x1f}
};

/* Un paquete cabe en la FIFO del PS. El primer byte distingue comandos y datos. */
static int oled_enviar(u8 control, const u8 *datos, unsigned cantidad)
{
    u8 paquete[16];
    if (cantidad > sizeof(paquete) - 1U) return XST_FAILURE;
    for (unsigned espera = 0; XIicPs_BusIsBusy(&i2c); ++espera) {
        if (espera >= 200U) return XST_FAILURE;
        usleep(10);
    }
    paquete[0] = control;
    memcpy(paquete + 1, datos, cantidad);
    return XIicPs_MasterSendPolled(&i2c, paquete, (int)cantidad + 1, DIRECCION_OLED);
}

int oled_linea(unsigned pagina, const char *texto)
{
    u8 pixeles[ANCHO_OLED] = {0};
    const u8 posicion[] = {(u8)(0xB0U | pagina), 0x00, 0x10};
    size_t n = strlen(texto);
    if (pagina >= 8U || n > ANCHO_OLED / 6U) return XST_FAILURE;
    size_t x = (ANCHO_OLED - n * 6U) / 2U;
    for (size_t i = 0; i < n; ++i, x += 6U) {
        unsigned char c = (unsigned char)texto[i];
        if (c >= ' ' && c <= 'Z') memcpy(&pixeles[x], fuente[c - ' '], 5);
    }
    if (oled_enviar(0x00, posicion, sizeof(posicion)) != XST_SUCCESS) return XST_FAILURE;
    for (size_t pos = 0; pos < sizeof(pixeles); pos += 15U) {
        size_t quedan = sizeof(pixeles) - pos;
        unsigned bloque = (quedan < 15U) ? (unsigned)quedan : 15U;
        if (oled_enviar(0x40, pixeles + pos, bloque) != XST_SUCCESS) return XST_FAILURE;
    }
    return XST_SUCCESS;
}

static int oled_preparar_bus(void)
{
    XIicPs_Config *cfg = XIicPs_LookupConfig(ID_I2C);
    if (cfg == NULL) return XST_FAILURE;
    if (XIicPs_ReadReg(cfg->BaseAddress, XIICPS_SR_OFFSET) & XIICPS_SR_BA_MASK) {
        /* UG585 I2C_RST_CTRL: reiniciar I2C0 sin afectar I2C1. */
        const UINTPTR slcr = XPAR_SLCR_BASEADDR;
        const UINTPTR reset = slcr + 0x224U;
        const u32 anterior = Xil_In32(reset);
        const u32 bloqueado = Xil_In32(slcr + 0x0CU) & 1U;
        if (bloqueado) Xil_Out32(slcr + 0x08U, 0xDF0DU);
        Xil_Out32(reset, anterior | 1U);
        (void)Xil_In32(reset); /* Asegurar que el reset se haya aplicado. */
        Xil_Out32(reset, anterior & ~1U);
        if (bloqueado) Xil_Out32(slcr + 0x04U, 0x767BU);
    }
    if (XIicPs_CfgInitialize(&i2c, cfg, cfg->BaseAddress) != XST_SUCCESS) return XST_FAILURE;
    return XIicPs_SetSClk(&i2c, 100000U);
}

int oled_iniciar_paso(unsigned paso)
{
    /* SSD1306 128 x 64, bomba de carga interna, direccionamiento por paginas. */
    const u8 inicio[] = {0xAE, 0xD5,0x80, 0xA8,0x3F, 0xD3,0x00, 0x40, 0x8D,0x14, 0x20,0x02};
    const u8 panel[] = {0xA1, 0xC8, 0xDA,0x12, 0x81,0x7F, 0xD9,0xF1, 0xDB,0x40, 0xA4, 0xA6, 0x2E};
    const u8 encender = 0xAF;
    switch (paso) {
    case 0:
        if (oled_preparar_bus() != XST_SUCCESS) return XST_FAILURE;
        return oled_enviar(0x00, inicio, sizeof(inicio));
    case 1:
        return oled_enviar(0x00, panel, sizeof(panel));
    case OLED_PASOS_INICIO - 1:
        return oled_enviar(0x00, &encender, 1);
    default:
        return oled_linea(paso - 2U, "");
    }
}
