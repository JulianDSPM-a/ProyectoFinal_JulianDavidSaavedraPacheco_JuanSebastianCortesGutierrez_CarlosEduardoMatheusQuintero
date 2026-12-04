# Arquitectura y protocolo

```mermaid
flowchart LR
  S[MQ-2 y PIR] --> Z[Zynq PS · control C original]
  T[temporizador_ms.v · PL 50 MHz] --> G[AXI GPIO tiempo]
  G --> Z
  Z --> A[Buzzer, válvula y OLED]
  Z --> N[Observador de eventos · 30 s]
  N --> I[Zybo I²C1 por EMIO · destino 0x42]
  E[ESP32 WROOM · MicroPython I2C] -->|Consulta| I
  I -->|Evento o telemetría| E
  E --> Q[Cola persistente y HTTPS]
  Q --> V[Vercel · API Node.js]
  V --> R[Redis · historial y suscripciones]
  V --> P[Web Push]
  P --> U[Responsable y contactos]
```

## Responsabilidad de cada parte

- `control_fugas.c/.h`: código recibido sin modificaciones; decide los actuadores.
- `temporizador_ms.v`: código recibido sin modificaciones; entrega el contador de milisegundos.
- `notificaciones.c`: observa estados y gas confirmado, crea eventos, cuenta 30 s de gas persistente tras el cierre con `ahora` del temporizador PL.
- `esp32_enlace.c`: configura el hardware I²C1 del Zynq con XIicPs y atiende la FIFO por interrupción. El bucle principal publica instantáneas y consume los ACK sin esperar lecturas. `gas_i2c.c` interpreta los comandos de aplicación.
- ESP32: inicia las transferencias con `machine.I2C`, verifica el CRC, guarda cada evento antes del ACK y lo envía por HTTPS con reintentos.
- Web: muestra telemetría e historial; no ordena reapertura ni decide cierres.

## Eventos

| Código | Generación | Destino |
| --- | --- | --- |
| 1 | Inicio del observador | Responsable |
| 2 | Entrada a corte por gas | Responsable |
| 3 | 30 s continuos con gas confirmado y válvula cerrada por fuga | Responsable + apoyo |
| 4 | Desaparición confirmada de gas durante el corte | Responsable |
| 5 | Entrada a vigilancia desde habilitación/rearme | Responsable |
| 6 | Retorno a vigilancia desde alerta con presencia | Responsable |

La urgencia se genera una vez por episodio. Si desaparece gas antes del plazo, se reinicia el conteo de persistencia. El gas confirmado sigue el filtro original de 500 ms. Recibir código 4 no reabre automáticamente la válvula.

## Protocolo de consulta I²C en 0x42

La ESP32 realiza cada escritura y lectura como una transacción con STOP. Usa la dirección de 7 bits `0x42`. La Zybo entrega dos bloques de 16 bytes para que cada lectura quepa en la FIFO hardware.

| Comando | Bytes escritos | Acción |
| --- | --- | --- |
| `0x10` | Opcode + ID de consulta | Capturar telemetría y seleccionar bloque 1 |
| `0x11` | Opcode + ID de consulta | Capturar el evento más antiguo y seleccionar bloque 1. Código cero si la cola está vacía |
| `0x12` | Opcode + mismo ID | Seleccionar bloque 2 de la misma captura |
| `0x20` | Opcode + sesión de 8 bytes + CRC16 | Fijar sesión al arranque si todavía está vacía |
| `0x21` | Opcode + sesión de 8 bytes + secuencia u32 + CRC16 | Confirmar escritura en flash. La Zybo retira el evento si es el primero de la cola |

La respuesta completa contiene opcode (1), ID de consulta (1), sesión (8), trama de aplicación (20) y CRC16 (2). La ESP32 valida el opcode, el ID y ambos CRC. Los campos numéricos y los CRC se codifican en little-endian.

La Zybo arranca con sesión vacía. La ESP32 lee la telemetría y escribe un identificador aleatorio de ocho bytes si la sesión está vacía. Tras leer de nuevo y ver el identificador confirmado, la ESP32 lo persiste antes de procesar eventos. Conserva los avisos pendientes bajo sus identificadores anteriores. Una confirmación de una sesión anterior no puede retirar un evento nuevo. El ACK de I²C confirma el guardado en flash de la ESP32. El envío push se gestiona después por la API.

Trama de 20 bytes, little-endian:

| Bytes | Campo |
| --- | --- |
| 0 | Magic `0xA7` |
| 1 | Versión `1` |
| 2 | Código 1–6; cero para telemetría |
| 3 | Bits: gas, PIR, presencia reciente, válvula cerrada, rearme listo |
| 4–7 | Secuencia u32 |
| 8–11 | Milisegundos del contador PL u32 |
| 12 | Nivel relativo MQ-2, 0–100 |
| 13 | Estado original, 0–4 |
| 14 | Segundos restantes antes del cierre según control original |
| 15 | Eventos descartados por cola FPGA llena, saturado a 255 |
| 16–17 | Reservados, cero |
| 18–19 | CRC16-CCITT-FALSE de bytes 0–17, polinomio 0x1021, inicio 0xFFFF |

## Persistencia, reintentos y límites

- FPGA: 16 eventos en RAM. No bloquea control si la ESP32 no responde; un exceso se registra en `dropped`. Un reinicio de la FPGA pierde eventos aún no confirmados.
- ESP32: 64 eventos pendientes en dos archivos alternos con CRC y lectura de verificación. Si se llena, no confirma nuevos eventos. Heartbeats no escriben flash. Desconexiones prolongadas y muchas alarmas pueden agotar ambas colas; no se promete almacenamiento ilimitado.
- Identificación: el ID de cada evento combina la sesión confirmada por la Zybo y su secuencia. Reiniciar solo la ESP32 conserva esa sesión y los eventos pendientes en flash. Reiniciar la Zybo abre otra sesión cuando recibe la siguiente consulta.
- HTTPS: verificación de CA y nombre, timeout de socket 8 s, reintentos de 2 a 60 s. El evento se elimina localmente tras HTTP 2xx.
- Servidor: registro de evento y deduplicación atómicos en Redis, bloqueo temporal por evento y estado por destinatario. Se reintentan solo destinatarios pendientes; 404/410 elimina una suscripción vencida. Un fallo entre aceptación push y guardado del recibo puede repetir el envío; `tag` estable ayuda a agrupar el aviso. No hay garantía de exactamente una entrega.
- Historial: últimos 50 eventos. Deduplicación y recibos: 7 días. Si una cola se retrasa más de siete días puede volver a generar notificaciones repetidas.
- Máximo 20 navegadores registrados. Claves separadas para ESP32, responsable y apoyo. Es un modelo de acceso compartido para la maqueta, sin cuentas individuales ni recuperación de contraseña.
- Telemetría: heartbeat cada 15 s; la web consulta cada 5 s mientras está abierta. Datos sin actualizar más de 45 s o enlace FPGA declarado caído se muestran sin conexión. No se genera una alerta remota de desconexión cuando la web está cerrada: eso requeriría un monitor externo periódico.
- Cuotas: consultas y heartbeats consumen solicitudes de Redis/Vercel. Ajustar `HEARTBEAT_MS` si se necesitan menos solicitudes y adaptar coherentemente el umbral de frescura web. El uso gratuito depende de las cuotas vigentes y del tiempo de funcionamiento; no se promete coste cero ilimitado.
- Si la OLED pierde comunicación, el control local continúa. La aplicación reintenta inicializarla cada 2 s y repinta las filas al recuperarla. La OLED usa I²C0 y el enlace ESP32 usa I²C1.
- El contador se satura tras aproximadamente 49,7 días. Esta integración se probó como maqueta de laboratorio.

## Referencias

- [XIicPs, controlador oficial AMD](https://xilinx.github.io/embeddedsw.github.io/iicps/doc/html/api/index.html).
- [MicroPython I2C v1.29](https://docs.micropython.org/en/v1.29.0/library/machine.I2C.html).
- [Zynq UG585, modo I²C destino](https://docs.amd.com/r/en-US/ug585-zynq-7000-SoC-TRM/Slave-Mode).
- [TLS en MicroPython](https://docs.micropython.org/en/latest/library/ssl.html).
- [Vercel Functions Node.js](https://vercel.com/docs/functions/runtimes/node-js).
- [Redis en Vercel](https://vercel.com/docs/redis).
