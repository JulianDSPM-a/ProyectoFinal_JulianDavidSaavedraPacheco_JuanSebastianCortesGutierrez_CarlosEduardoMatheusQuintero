/* Zynq I2C1 peripheral in target mode. UG585, Slave Receiver / Transmitter. */
#include "esp32_enlace.h"
#include "gas_i2c.h"
#include "xiicps.h"
#include "xinterrupt_wrap.h"
#include "xparameters.h"
#include <string.h>

static XIicPs bus;
static GasI2c buzon;
static uint8_t rx[XIICPS_FIFO_DEPTH];
static unsigned recibidos;
static bool trama_larga, bloque_enviado;

static const uint32_t errores_fifo = XIICPS_IXR_RX_UNF_MASK |
                                 XIICPS_IXR_RX_OVR_MASK | XIICPS_IXR_TX_OVR_MASK;

static const uint32_t interrupciones = XIICPS_IXR_DATA_MASK | XIICPS_IXR_COMP_MASK |
                                       XIICPS_IXR_NACK_MASK | XIICPS_IXR_RX_UNF_MASK |
                                       XIICPS_IXR_RX_OVR_MASK | XIICPS_IXR_TX_OVR_MASK;

_Static_assert(GAS_I2C_BLOQUE <= XIICPS_FIFO_DEPTH, "El bloque debe caber en la FIFO");

static void limpiar_fifo(UINTPTR base)
{
    uint32_t control = XIicPs_ReadReg(base, XIICPS_CR_OFFSET);
    XIicPs_WriteReg(base, XIICPS_CR_OFFSET, (control & ~XIICPS_CR_HOLD_MASK) | XIICPS_CR_CLR_FIFO_MASK);
}

static void atender_i2c(void *ref)
{
    XIicPs *instancia = ref;
    UINTPTR base = instancia->Config.BaseAddress;
    uint32_t irq = XIicPs_ReadReg(base, XIICPS_ISR_OFFSET);
    XIicPs_WriteReg(base, XIICPS_ISR_OFFSET, irq);
    irq &= interrupciones;
    uint32_t estado_bus = XIicPs_ReadReg(base, XIICPS_SR_OFFSET);

    if (irq & errores_fifo) {
        recibidos = 0;
        trama_larga = bloque_enviado = false;
        buzon.bloque_listo = false;
        limpiar_fifo(base);
        return;
    }

    if (estado_bus & XIICPS_SR_RXRW_MASK) {
        if (irq & (XIICPS_IXR_NACK_MASK | XIICPS_IXR_COMP_MASK)) {
            if (estado_bus & XIICPS_SR_TXDV_MASK) limpiar_fifo(base);
            bloque_enviado = false;
        } else if ((irq & XIICPS_IXR_DATA_MASK) && !bloque_enviado) {
            const uint8_t *datos = gas_i2c_bloque(&buzon);
            bloque_enviado = true;
            for (unsigned i = 0; i < GAS_I2C_BLOQUE; ++i)
                XIicPs_WriteReg(base, XIICPS_DATA_OFFSET, datos[i]);
        }
        return;
    }

    if (!(irq & (XIICPS_IXR_DATA_MASK | XIICPS_IXR_COMP_MASK))) return;
    for (unsigned i = 0; i < XIICPS_FIFO_DEPTH; ++i) {
        if (!(XIicPs_ReadReg(base, XIICPS_SR_OFFSET) & XIICPS_SR_RXDV_MASK)) break;
        uint8_t dato = (uint8_t)XIicPs_ReadReg(base, XIICPS_DATA_OFFSET);
        if (recibidos < sizeof rx) rx[recibidos++] = dato;
        else trama_larga = true;
    }
    if (irq & XIICPS_IXR_COMP_MASK) {
        gas_i2c_comando(&buzon, rx, trama_larga ? 0 : recibidos);
        recibidos = 0;
        trama_larga = false;
    }
}

bool esp32_enlace_iniciar(void)
{
    XIicPs_Config *cfg = XIicPs_LookupConfig(XPAR_XIICPS_1_BASEADDR);
    if (!cfg || XIicPs_CfgInitialize(&bus, cfg, cfg->BaseAddress) != XST_SUCCESS) return false;
    if (XIicPs_SetOptions(&bus, XIICPS_7_BIT_ADDR_OPTION) != XST_SUCCESS) return false;
    /* In target mode these divisors govern SDA sampling; the ESP32 drives SCL. */
    if (XIicPs_SetSClk(&bus, 100000U) != XST_SUCCESS) return false;

    XIicPs_SetupSlave(&bus, GAS_I2C_DIRECCION);
    if (XSetupInterruptSystem(&bus, atender_i2c, cfg->IntrId, cfg->IntrParent,
                             XINTERRUPT_DEFAULT_PRIORITY) != XST_SUCCESS) return false;

    XIicPs_WriteReg(cfg->BaseAddress, XIICPS_ISR_OFFSET, XIICPS_IXR_ALL_INTR_MASK);
    /* Do not discard a prepared block when SCL is stretched for the DATA IRQ. */
    XIicPs_EnableInterrupts(cfg->BaseAddress, interrupciones);
    return true;
}

void esp32_enlace_servir(void)
{
    /* The interrupt reads only these snapshots. Control and actuator code stay in main. */
    uint32_t cpsr;
    __asm__ volatile ("mrs %0, cpsr\n\tcpsid i" : "=r"(cpsr) :: "memory");
    if (buzon.ack_pendiente) {
        notificaciones_confirmar(buzon.ack);
        buzon.ack_pendiente = false;
    }
    notificaciones_estado(buzon.estado);
    if (!notificaciones_pendiente(buzon.evento))
        memcpy(buzon.evento, buzon.estado, NOTIF_TRAMA);
    __asm__ volatile ("msr cpsr_c, %0" :: "r"(cpsr) : "memory");
}
