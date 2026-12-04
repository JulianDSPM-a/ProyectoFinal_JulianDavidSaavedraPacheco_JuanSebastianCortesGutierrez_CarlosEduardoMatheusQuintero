# Validación del proyecto final · noviembre y diciembre de 2026

## Código original

Se compararon byte por byte los archivos de control, periféricos, OLED, pantalla y `temporizador_ms.v`. Control, periféricos y temporizador coinciden con los archivos recibidos. Las copias integradas de OLED y pantalla incorporan recuperación de I²C. Los hashes SHA-256 están en `originales_verificados.json`. Los originales permanecen en Downloads.

## Vivado

Vivado 2025.2 generó el proyecto para `xc7z010clg400-1`, validó el Block Design con I²C1 por EMIO, completó síntesis e implementación, produjo bitstream y exportó XSA con bitstream.

- WNS: **+12,067 ns**.
- WHS: **+0,027 ns**.
- TNS/THS: **0**, sin endpoints que incumplan las restricciones especificadas.
- DRC final: **0 errores**, advertencia `RTSTAT-10` de redes de SmartConnect sin cargas enrutables.
- Permanecen advertencias de temporización de entradas/salidas del diseño original sin delays externos y avisos de skew DDR de la configuración PS recibida. No se modificó esa configuración para ocultar avisos. Que se cumplan las restricciones declaradas no prueba eléctricamente el bus externo ni los sensores.

Esta etapa verificó la implementación en Vivado. Las pruebas en placa se registran en las secciones de I²C y del servo. [Informes de temporización y DRC](../evidencias/vivado)

## Temporizador Verilog

Simulación XSIM aprobada: división a milisegundos y reset del módulo original, con `CLK_HZ=10000` para acelerar la prueba. El hardware conserva `CLK_HZ=50000000`. No se modificó el RTL para simularlo.

```powershell
& 'C:\AMDDesignTools\2025.2\Vivado\bin\vivado.bat' -mode batch -source G:/fpga/scripts/simulate.tcl
```

El Icarus instalado se cerró con error al iniciarse; la comprobación se completó con XSIM.

## Lógica C de notificaciones

Prueba nativa compilada con `-Wall -Wextra -Werror` y ejecutada correctamente. Comprueba:

- Cierre inmediato sin presencia reciente y generación del evento correspondiente.
- Espera original de 15 s con presencia; memoria PIR original de 30 s.
- Urgencia exactamente tras 30 s de persistencia después del cierre, una por episodio.
- Reinicio del conteo de urgencia al despejarse el gas.
- Cancelación original de alerta cuando se despeja a tiempo.
- Válvula cerrada hasta rearme físico permitido.
- CRC y rechazo de un ACK de otra secuencia.

## Compilación Vitis

Se reutilizó la plataforma del XSA integrado, con BSP standalone para Cortex-A9, FSBL y ambos periféricos I²C. La aplicación completa, de ocho fuentes C, se recompiló para usar I²C1 en modo destino. El resultado está en `fpga/build/vitis/detector_hibrido/build/detector_hibrido.elf` y se copia a `entrega`.

Los archivos originales se preservaron; los avisos existentes de compilación del BSP/FSBL generado no se ocultaron. Las fuentes nuevas pasaron también una comprobación ARM con `-Wall -Wextra -Werror` usando los headers del BSP regenerado.

## Firmware Python

Seis pruebas automatizadas aprobadas. Comprueban la decodificación y los CRC, la recuperación de la cola en flash, su capacidad, la deduplicación entre sesiones, la consulta en dos bloques y el ACK después de guardar. La prueba C del destino comprueba que ambas mitades salen de la misma instantánea y que un ACK corrupto o de otra sesión no retira eventos.

```powershell
python -m unittest discover -s tests -p test_firmware.py -v
python -m compileall -q firmware/esp32
```

El WROOM usa `machine.I2C` como controlador. En la ESP32 conectada inicialmente por COM7 se verificaron MicroPython 1.29.0, la conexión Wi-Fi, la sincronización NTP, el certificado TLS y el reconocimiento de `DEVICE_TOKEN` por GasGuard en producción. Después de copiar `main.py`, un reinicio confirmó el arranque automático y la consulta a `0x42`. Sin la Zybo, el controlador devolvió el `ENODEV` esperado.

### Prueba I²C con las dos placas — 26 de noviembre de 2026

La ESP32 en COM3 detectaba `0x42` y recibía bloques de ceros. El ELF original dejaba los divisores del I²C1 en cero y trataba el timeout de SCL como un fallo que invalidaba la respuesta pendiente, incluso si la interrupción incluía una solicitud de datos. El ELF corregido configura el muestreo del destino para el bus de 100 kHz y conserva activas las interrupciones de datos, finalización, NACK y errores de FIFO. La ESP32 sigue validando ambos CRC. [AMD UG585, transmisión en modo destino](https://docs.amd.com/r/en-US/ug585-zynq-7000-SoC-TRM/Slave-Transmitter).

El primer reemplazo por JTAG reinició solo el procesador y el I²C1 quedó ocupado. El reinicio completo de la Zybo y la carga del bitstream original junto con el nuevo ELF liberaron el bus. Se verificó por JTAG el cambio de los divisores y la máscara de interrupciones. A 100 kHz la ESP32 volvió a detectar `0x42`, recibió una trama con datos y completó 100 consultas de telemetría consecutivas sin errores. Esta prueba solo leyó el bus.

## Aplicación web

Pruebas Node de autorización, destinatarios por prioridad, deduplicación, reintento parcial, baja de suscripciones vencidas, validación de endpoints push y telemetría. Prueba DOM automatizada de React: render del monitor, selector de escenarios, navegación y diálogo de acceso. No se usa un navegador del usuario en estas pruebas.

Ocho pruebas y compilación Vite de producción aprobadas el 3 de diciembre. En una verificación anterior se obtuvo también HTTP 200 en local. [Registro de pruebas](../evidencias/pruebas-software.txt)

```powershell
cd web
npm test
npm run build
```

Las pruebas de interfaz se ejecutaron en un DOM simulado. El video de funcionamiento y la foto del montaje complementarán los registros de banco. [Material de la demostración](../evidencias/video/README.md)

## Configuración del monitor remoto

El 3 de diciembre, el endpoint público de GasGuard en Vercel respondió `configured: true` y publicó la clave VAPID pública. La API calcula ese estado a partir de la configuración del almacén y de sus credenciales. La recepción de eventos de banco en teléfonos se documentará en el video. Las pruebas automatizadas de Web Push usan un proveedor simulado. [Configuración pública](https://gasguard-xi.vercel.app/api/config)

## Casos de banco para la demostración

Simular DO/PIR con niveles compatibles con el montaje. No liberar gas combustible.

| Prueba | Resultado esperado |
| --- | --- |
| Inicio sin gas | Cerrada hasta 5 s sin gas y pulsación nueva de BTN4 |
| Fuga sin presencia reciente | Cierre local inmediato, buzzer y aviso al responsable |
| Gas persiste 29 s tras cierre | Sin urgencia todavía |
| Gas persiste 30 s tras cierre | Una urgencia al responsable y apoyo |
| Gas desaparece antes de los 30 s | No urgencia; aviso de gas despejado, válvula permanece cerrada |
| PIR reciente + fuga | Comportamiento original: espera de hasta 15 s, buzzer |
| Gas desaparece y cumple cancelación original | Retorno a vigilancia, sin cerrar por la integración |
| Pulso BTN4 con gas presente | No permite reapertura |
| ESP32 apagada | El control local debe continuar; se acumulan eventos en la cola FPGA |
| Wi-Fi desconectado | La ESP32 conserva eventos; al volver Internet se reenvían |
| Reiniciar ESP32 con eventos guardados | Recupera la cola y deduplica reenvíos |
| Reiniciar solo FPGA | Handshake crea otra época y los eventos previos guardados siguen pendientes |
| Desconectar I²C | Monitor indica datos no recientes; control local sigue activo |
| Permiso push denegado | Mensaje de ayuda; no se anuncia suscripción correcta |

Registrar en laboratorio tiempo de detección, cierre, ACK y recepción push. El estado de válvula es el mando eléctrico, no una medición de posición física.

## Variante de maqueta con servomotor

El test de `servo_valvula.v` a 50 MHz verificó el período de 20 ms, los pulsos de 1,2 ms para cierre y 1,8 ms para apertura, el cambio de posición entre períodos, el paso directo del buzzer y la salida PWM baja durante reset.

Vivado 2025.2 generó el bitstream para la Zybo Z7-10 con cero errores de DRC. El reporte de pines confirma la salida PWM de 3,3 V en H15 (JE4), con el buzzer en V12 (JE1) y el enlace I²C en V15/W15. Se compararon con la plataforma anterior el mapa de direcciones AXI, los parámetros de los periféricos y las conexiones I²C. La misma aplicación de Vitis conserva el mando de apertura y las condiciones de rearme.

En banco se cargó el bitstream del servo con el mismo ELF. La UART mostró `VIGILANCIA` tras pulsar BTN4 y se observó que el servo abrió. Se simuló gas durante una iteración mediante el depurador, con JE2 conectado al MQ-2. Se registró `CORTE POR GAS` y se observó que el brazo volvió a cierre y permaneció cerrado. La ESP32 se mantuvo pausada durante la prueba. [Extracto de la UART](../evidencias/banco/uart-zybo-servo.txt)

El 30 de noviembre se ajustaron los pulsos a **2,0 ms en apertura** y **1,0 ms en cierre**, manteniendo 50 Hz y el sentido de giro. El test de Verilog verificó ambos pulsos y el cambio de posición entre períodos. La referencia mecánica es el brazo hacia abajo en apertura. Queda pendiente medir el ángulo de cierre en el servo del montaje.

## Recuperación de la OLED

Con la pantalla detenida en 0 %, la UART de la Zybo siguió enviando datos. Se leyeron por JTAG muestras de VAUX14 equivalentes al 4–5 % y el indicador de bus ocupado en I²C0 se mantuvo activo durante las muestras. El firmware anterior dejaba de actualizar la pantalla después de la primera escritura fallida.

El firmware corregido vuelve a intentar la inicialización cada 2 s y la distribuye entre iteraciones del control. Si el controlador I²C0 sigue ocupado al reintentar, se reinicia ese periférico. La prueba de C simuló tanto un fallo al arrancar como uno después de mostrar 0 %, y comprobó que la pantalla se vuelve a dibujar con el 5 %. El ELF también pasó la compilación ARM de Vitis con las advertencias tratadas como errores.
