# GasGuard · Sistema inteligente de detección de fugas de gas

Proyecto final de Electrónica Digital II · Universidad Nacional de Colombia, sede Bogotá · 2026-2

| Integrantes |
| --- |
| Julián David Saavedra Pacheco |
| Juan Sebastián Cortés Gutiérrez |
| Carlos Eduardo Matheus Quintero |

- [Repositorio del proyecto final en GitHub](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero)
- [Presentación utilizada en la sustentación (PDF, 33 diapositivas)](entrega/presentacion-gasguard.pdf)
- [Video de funcionamiento de GasGuard (MP4, 14 min 23 s)](evidencias/video/gasguard-demostracion.mp4)
- [Guía de evaluación del proyecto final](https://github.com/jovelasquezs/2026-2_Lab_Electronica_Digital_2_G3yG4/tree/main/labs/proyecto_final)

<<<<<<< HEAD
**Para ejecutar en la Zybo Z7-10**, abre [gasguard.xpr](fpga/vivado/gasguard.xpr) en Vivado 2025.2 y sigue la [guía de Vivado y Vitis](docs/PUESTA_EN_MARCHA.md). Puedes cargar los archivos de `entrega/` directamente o reconstruirlos desde `fpga/`. El control local en la Zybo funciona con la ESP32 desconectada.

Un integrante realiza la entrega del grupo en el espacio del curso con el enlace al repositorio, la presentación, el video y los tres nombres completos.

=======
>>>>>>> a8b269714b502d6f7a356d01e2d0e295641bb904
## 1. Descripción y objetivos

Una fuga sin supervisión puede continuar mientras se acumula gas. GasGuard implementa una maqueta con la **Zybo Z7-10** que detecta una condición de alarma con un MQ-2, utiliza el movimiento reciente medido por un PIR para decidir cuándo cerrar y acciona una alarma sonora. Una OLED indica el estado en el montaje. La ESP32 envía telemetría y eventos al monitor web, desde el cual se distribuyen avisos Web Push.

**Objetivo general.** Diseñar e integrar un detector de fugas con control local en el procesador ARM de la Zybo Z7-10, un temporizador en la lógica programable y un canal de aviso remoto.

**Objetivos específicos**

- Adquirir y acondicionar la señal de detección y nivel relativo del MQ-2 y la señal de movimiento del PIR.
- Implementar en Vitis la máquina de estados que controla el buzzer, la orden de válvula y el rearme físico. Usar la base de tiempo en Verilog para los plazos.
- Mostrar el estado en la OLED y transmitir eventos con verificación de integridad a la ESP32. Mostrar telemetría e historial y distinguir los avisos del responsable de los avisos de apoyo.
- Verificar por separado el diseño digital, el funcionamiento del control en la placa y la cadena remota mediante casos de prueba reproducibles.

## 2. Arquitectura y periféricos

```mermaid
flowchart LR
    MQ["MQ-2"] -->|"DO · JE2"| GPIO["AXI GPIO de gas"]
    MQ -->|"AO · divisor · VAUX14"| ADC["XADC Wizard"]
    PIR["PIR HC-SR501"] -->|"JE3"| GPIO
    TIMER["Temporizador Verilog · 50 MHz"] --> TIME["AXI GPIO de tiempo"]
    BUTTON["BTN4 · MIO50"] --> ARM["PS · Cortex-A9 0<br/>Aplicación C en Vitis"]
    GPIO <-->|"AXI4-Lite"| ARM
    ADC -->|"AXI4-Lite"| ARM
    TIME -->|"AXI4-Lite"| ARM
    GPIO -->|"JE1"| BUZZ["Buzzer"]
    GPIO --> DRIVE["Mando digital o PWM"]
    DRIVE -->|"JE4"| VALVE["Actuador de válvula"]
    ARM -->|"I²C0"| OLED["OLED"]
    ARM <-->|"I²C1 por EMIO"| ESP["ESP32 WROOM · controlador I²C"]
    ESP -->|"Wi-Fi · HTTPS"| API["API Node.js en Vercel"]
    API <--> REDIS["Redis"]
    API -->|"Web Push"| CLIENT["Navegadores suscritos"]
    CLIENT -->|"Consulta del monitor React"| API
```

*Figura 1. El PS decide el estado del detector. La PL adquiere las señales y proporciona la base de tiempo. La ESP32 transporta datos y eventos.*

| Tipo | Periférico | Conexión en la Zybo | Función |
| --- | --- | --- | --- |
| Entrada 1 | MQ-2 | DO en JE2 (W16). AO acondicionada en JA1/JA7 (N15/N16, VAUX14) | DO activo en bajo para detectar. AO para indicar el nivel relativo. Ambas señales provienen del mismo periférico. |
| Entrada 2 | PIR HC-SR501 | JE3 (J15) | Indica movimiento y actualiza la memoria de presencia. |
| Salida 1 | Buzzer | JE1 (V12), con etapa de mando | Alarma sonora con patrón repetitivo de dos pulsos breves y uno largo. |
| Salida 2 | Actuador de válvula | JE4 (H15) | Mando digital de la etapa de electroválvula o PWM para el servo de la maqueta, según el bitstream. |
| Salida 3 | OLED | I²C0 del Zynq, dirección `0x3C` | Muestra estado, nivel relativo y mensajes de cuenta regresiva o rearme. |
| Entrada auxiliar | BTN4 | MIO50 del PS | Rearme manual con antirrebote de 30 ms. |
| Comunicación | ESP32 DevKit/WROOM | JC1 (V15) a GPIO22/SCL y JC2 (W15) a GPIO21/SDA | I²C1 a 100 kHz. La ESP32 inicia las transacciones y la Zybo responde en `0x42`. Bus de 3,3 V con tierra común y dos resistencias de 4,7 kΩ. |

El mínimo de la guía lo cumplen el **MQ-2 y el PIR** como entradas, y el **buzzer y el actuador** como salidas. La OLED añade una salida de diagnóstico y BTN4 sirve de entrada auxiliar. El servo usa alimentación externa. El mando de la bobina pasa por su etapa de potencia. Las asignaciones están en [detector_gas.xdc](fpga/constraints/detector_gas.xdc) y [esp32_i2c.xdc](fpga/constraints/esp32_i2c.xdc).

## 3. Implementación

### 3.1. Vivado y comunicación entre hardware y software

El diseño de bloques `Sistema_gas` conecta el puerto maestro `M_AXI_GP0` del Zynq a los periféricos mediante SmartConnect. `FCLK_CLK0` distribuye 50 MHz a la PL y a los bloques AXI. El temporizador divide ese reloj en 50 000 ciclos por milisegundo y entrega un contador de 32 bits al GPIO de tiempo. El módulo PWM de la variante con servo toma el mando de apertura al inicio de cada trama de 20 ms. Sus pulsos son de 1,0 ms para cierre y 2,0 ms para apertura. Muestrear el mando entre tramas evita acortar un pulso que ya empezó. El bit del buzzer pasa directo en ambas variantes. [Diseño de bloques del servo](fpga/vivado/Sistema_gas.bd) · [Temporizador](fpga/src/temporizador_ms.v) · [PWM del servo](fpga/src/servo_valvula.v)

| Periférico | Dirección base | Acceso desde C |
| --- | --- | --- |
| `axi_gpio_gas` | `0x41200000` | Canal 1 para DO/PIR. Canal 2 para buzzer y válvula. |
| `axi_gpio_tiempo` | `0x41210000` | Lectura del contador de milisegundos. |
| `xadc_wiz_0` | `0x43C00000` | Lectura de los 12 bits del canal VAUX14. |
| I²C0 del PS | `0xE0004000` | Escritura en la OLED. |
| I²C1 del PS | `0xE0005000` | Modo destino mediante el controlador `XIicPs`. EMIO lleva SCL y SDA a los pines de la PL. |

Vivado 2025.2 configura el dispositivo `xc7z010clg400-1`. El [script de construcción](fpga/scripts/build.tcl) completa el diseño, expone I²C1 por EMIO, añade las restricciones, genera el bitstream y exporta el XSA. La opción `--servo` usa el mismo diseño de bloques integrado que `gasguard.xpr`, con el módulo PWM en la salida JE4. El mapa del XSA se traslada al BSP de Vitis y se consulta mediante las definiciones de `xparameters.h`. [Puesta en marcha de Vivado y Vitis](docs/PUESTA_EN_MARCHA.md#2-vivado-20252)

![Diseño de bloques en Vivado de la variante con servo, con el Zynq, SmartConnect, AXI GPIO, XADC, temporizador y puerto I²C1](evidencias/vivado/servo/diagrama-bloques.png)

*Figura 2. Diseño de bloques de la variante con servo. SmartConnect conecta el PS con los dos AXI GPIO y el XADC. `gas_adc` entra por VAUX14, el GPIO de tiempo recibe el contador de 32 bits y `servo_valvula_0` recibe el mando de salida del GPIO de gas. El puerto `esp32_iic` expone I²C1.*

### 3.2. Aplicación Vitis en el procesador ARM

[Vitis 2025.2](fpga/scripts/build_vitis.py) crea una plataforma con el XSA integrado y el dominio `standalone` sobre `ps7_cortexa9_0`. El [ELF entregado](entrega/gasguard.elf) se ejecuta en el Cortex-A9 0. En cada vuelta, [main.c](fpga/vitis/src/main.c) lee los sensores, el temporizador y BTN4, ejecuta la FSM y aplica el mando al buzzer y la válvula. Luego actualiza los eventos, el enlace ESP32, la UART y la OLED. La espera de 10 ms del bucle regula el sondeo. Los plazos se calculan con la lectura de la PL. Si el reloj se detiene o retrocede, la aplicación ordena el cierre y termina con error.

La salida digital del MQ-2 gobierna la decisión de alarma. [perifericos.c](fpga/vitis/src/perifericos.c) convierte la muestra analógica a un porcentaje relativo con la referencia experimental de 914 mV en el divisor para una entrada de 5,00 V. Redondea el cociente `100000 × ADC / (4096 × 914)` y limita el resultado a 100. El porcentaje sirve para visualización y telemetría.

### 3.3. Máquina de estados y tiempos

```mermaid
stateDiagram-v2
    state "Espera de habilitación" as ESPERA
    state "Vigilancia" as VIGILANCIA
    state "Alerta con presencia" as ALERTA
    state "Corte por gas" as CORTE
    state "Aviso de revisión" as REVISION
    [*] --> ESPERA
    ESPERA --> VIGILANCIA: BTN4 y rearme habilitado
    ESPERA --> CORTE: Gas detectado
    VIGILANCIA --> ALERTA: Gas y presencia reciente
    VIGILANCIA --> CORTE: Gas sin presencia reciente
    ALERTA --> CORTE: Pasan 15 s o vence memoria PIR
    ALERTA --> VIGILANCIA: 4 s sin gas antes de condición de corte
    CORTE --> REVISION: Flanco de subida del PIR
    CORTE --> VIGILANCIA: BTN4 y rearme habilitado, sin nuevo movimiento
    REVISION --> VIGILANCIA: BTN4 y rearme habilitado
```

*Figura 3. Transiciones de la FSM en el Cortex-A9. La orden es de apertura en Vigilancia y Alerta con presencia. En los otros estados se ordena cierre.*

| Tiempo | Aplicación |
| --- | --- |
| 30 s | Memoria desde la última muestra activa del PIR. El PIR mide movimiento y la presencia reciente es una inferencia del programa. |
| Hasta 15 s | Demora de cierre con presencia reciente. Si vence la memoria del PIR, el corte puede ocurrir antes. |
| 500 ms | Ausencia continua de gas para desactivar la detección confirmada. La activación se toma en la primera lectura de DO activo. |
| 4 s | Ausencia continua de gas para cancelar la alerta con presencia. Si en la misma iteración ya se cumple una condición de corte, el cierre tiene prioridad. |
| 5 s | Ausencia continua de gas antes de admitir una nueva pulsación de BTN4. Si hubo corte, también deben haber pasado al menos 5 s desde ese corte. |
| 30 s | Persistencia de gas confirmado después del corte para emitir la urgencia. El intervalo empieza de nuevo si se confirma que el gas se despejó antes de completar los 30 s. |

Cuando se detecta gas sin presencia reciente, el PS pasa a corte en la misma vuelta de control. Con presencia reciente, suena el buzzer y la OLED muestra la cuenta regresiva. Una vez cerrado, que el gas se despeje o que alguien active el PIR cambia el aviso mostrado, mientras que la reapertura exige el rearme físico. [FSM y buzzer](fpga/vitis/src/control_fugas.c) · [Constantes de control](fpga/vitis/src/control_fugas.h) · [Pantalla y recuperación I²C0](fpga/vitis/src/pantalla.c)

### 3.4. Telemetría, eventos y Web Push

El [observador de eventos en C](fpga/vitis/src/notificaciones.c) registra inicio, corte, urgencia, gas despejado, rearme y cancelación. La urgencia se encola una vez por episodio y llega al responsable y los contactos de apoyo. Los cinco eventos restantes se dirigen al responsable. Separar el observador de la FSM permite que la placa siga controlando sus salidas durante una desconexión de la ESP32 o Internet.

La [capa I²C](fpga/vitis/src/gas_i2c.c) entrega una trama de aplicación de 20 bytes con CRC16 dentro de una respuesta de 32 bytes. La ESP32 lee dos bloques de 16 bytes de la misma captura para ajustarse a la FIFO del controlador. La sesión identifica el arranque de la Zybo y, combinada con la secuencia, identifica cada evento. La ESP32 verifica ambos CRC y persiste el evento en flash antes de enviar el ACK que permite retirarlo de la cola de la Zybo. Luego lo transmite por HTTPS con validación TLS y reintentos de 2 a 60 s. [Firmware MicroPython](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/tree/f3a29da1095f7c12396c51d733e52848a71bbb58/firmware/esp32) · [Protocolo, campos de trama y política de reintentos](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/blob/f3a29da1095f7c12396c51d733e52848a71bbb58/docs/ARQUITECTURA.md)

La API Node.js valida la solicitud, guarda la telemetría y el historial en Redis y registra la aceptación de cada aviso por destinatario para evitar reenvíos en condiciones normales. Un *service worker* muestra el aviso en navegadores suscritos que concedieron permiso. El monitor React muestra el nivel relativo, estado del detector, orden de válvula y eventos. El modo **DEMO** usa escenarios de ejemplo. El modo **EN VIVO** requiere una clave de acceso del rol correspondiente y telemetría reciente. [Monitor GasGuard](https://gasguard-xi.vercel.app/) · [Código del monitor y la API](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/tree/f3a29da1095f7c12396c51d733e52848a71bbb58/web)

## 4. Resultados y validación

### 4.1. Implementación y pruebas reproducibles

| Resultado de Vivado 2025.2 | Mando digital · 25 nov. | PWM para servo · 30 nov. |
| --- | ---: | ---: |
| WNS, holgura mínima de *setup* | +12,067 ns | +12,507 ns |
| WHS, holgura mínima de *hold* | +0,027 ns | +0,013 ns |
| TNS y THS | 0 ns | 0 ns |
| Errores DRC | 0 | 0 |
| LUT de la PL | 1.061 / 17.600 | 1.095 / 17.600 |
| Registros de la PL | 1.532 / 35.200 | 1.554 / 35.200 |

Ambas variantes cumplieron las restricciones temporales declaradas tras el enrutado y conservaron la advertencia `RTSTAT-10` por redes sin cargas enrutables de SmartConnect. Persisten advertencias de retardos de E/S externa y de *skew* DDR. El WNS de +12,1 ns de la presentación corresponde al redondeo del informe de mando digital. [Reportes de Vivado](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/tree/f3a29da1095f7c12396c51d733e52848a71bbb58/evidencias/vivado)

| Nivel | Resultado y alcance | Evidencia |
| --- | --- | --- |
| Simulación RTL | El temporizador incrementa en milisegundos y se reinicia. El PWM del servo cumple 50 Hz, 1,0/2,0 ms, conmutación entre tramas y salida PWM baja en reset. | [Bancos de prueba](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/tree/f3a29da1095f7c12396c51d733e52848a71bbb58/tests) · [Registro de verificación](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/blob/f3a29da1095f7c12396c51d733e52848a71bbb58/evidencias/pruebas-software.txt) |
| Lógica en C | Cubrió cierre sin presencia, espera con PIR, corte temporizado, cancelación, persistencia para urgencia, rearme, ACK y recuperación de OLED con fallos simulados. | [Validación detallada](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/blob/f3a29da1095f7c12396c51d733e52848a71bbb58/docs/VALIDACION.md) |
| Firmware ESP32 | Seis pruebas aprobadas de trama y CRC, sesiones, capacidad y recuperación de la cola, y persistencia antes del ACK. | [Prueba automatizada](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/blob/f3a29da1095f7c12396c51d733e52848a71bbb58/tests/test_firmware.py) |
| Monitor y API | Ocho pruebas aprobadas de autorización, destinatarios, reintentos, telemetría y comportamiento del monitor en DOM simulado. Compilación de producción correcta. | [Pruebas web](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/tree/f3a29da1095f7c12396c51d733e52848a71bbb58/web/tests) · [Registro de verificación](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/blob/f3a29da1095f7c12396c51d733e52848a71bbb58/evidencias/pruebas-software.txt) |
| Aplicación remota | El 3 de diciembre, la configuración pública de producción respondió `configured: true` y anunció clave VAPID pública. La recepción de avisos del montaje se revisará con el video. | [Configuración pública](https://gasguard-xi.vercel.app/api/config) |

### 4.2. Pruebas de banco y evidencia de la demostración

| Caso | Comportamiento que se verifica | Evidencia disponible |
| --- | --- | --- |
| Arranque y habilitación | El control inicia en espera con el actuador cerrado. BTN4 permite pasar a vigilancia al cumplirse la condición de ausencia de gas. | Registro UART y observación del movimiento del servo en banco. |
| Detección sin PIR reciente | La FSM entra a corte en la misma vuelta y ordena cierre y alarma sonora. | Prueba en C y registro UART de corte con detección simulada durante una iteración, usando la Zybo física y el servo. |
| Gas con PIR reciente | Suena el buzzer, se indica la cuenta regresiva y, si la detección continúa, se ordena el cierre. Si pasan 4 s sin gas antes de la condición de corte, retorna a vigilancia. | Lógica verificada en C. Secuencia física por revisar en el video. |
| Gas persistente tras el cierre | A los 30 s de detección confirmada continua se encola una urgencia. Los dos roles deben recibirla en el montaje conectado. | Umbral verificado en C y distribución por rol probada con proveedor simulado. Recepción por revisar en el video. |
| Gas despejado y rearme | Se anuncia que el gas se despejó, se conserva el cierre y se rechaza BTN4 mientras haya gas. Con el plazo cumplido y una nueva pulsación, vuelve a vigilancia. | Condiciones de rearme en el código y pruebas en C. El registro UART muestra la transición a aviso de revisión. Secuencia completa por revisar en el video. |
| I²C y desconexión | La ESP32 lee telemetría válida. El ARM conserva el control si la ESP32 está fuera de servicio. | Registro técnico de 100 consultas consecutivas sin error a 100 kHz. El ensayo de movimiento del servo se hizo con la ESP32 pausada. Queda por registrar la reconexión con eventos en cola. |

El ensayo de UART sirve como evidencia de ejecución de la aplicación C en el Cortex-A9. Registra `DO=1` en la línea de corte porque la detección se inyectó en el depurador durante una iteración y la columna DO conserva la lectura eléctrica. El movimiento del brazo se observó en esa prueba. Los pulsos definitivos se comprobaron después por simulación y queda por documentar el recorrido del brazo con ese ajuste. [Extracto UART](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/blob/f3a29da1095f7c12396c51d733e52848a71bbb58/evidencias/banco/uart-zybo-servo.txt) · [Bitstream y ELF](entrega) · [Casos del video](evidencias/video/README.md)

La diapositiva 31 resume los escenarios reportados durante la exposición. La demostración grabada está incluida y la foto del montaje queda pendiente. El ELF y el registro UART documentan la ejecución de la aplicación en el ARM. [Material de la demostración](evidencias/video/README.md)

### 4.3. Límites

- El MQ-2 presenta un nivel relativo del ADC. Para cuantificar concentración en ppm harían falta calibración con referencias y caracterización del sensor.
- La válvula reportada por el monitor corresponde a la **orden** del PS. La maqueta carece de un sensor de posición. El servo puede quedarse en su posición si pierde alimentación y el recorrido real depende del montaje. La validación física se hace en banco, sin gas combustible ni presión.
- El Web Push depende de la conexión, de las suscripciones y del sistema operativo. La aceptación del proveedor confirma el envío, mientras que la recepción se comprueba en el dispositivo. La aplicación puede repetir un aviso si falla después de que el proveedor lo acepte pero antes de guardar el recibo.
- Hay espacio para 16 eventos en RAM de la Zybo y 64 en la ESP32. Un reinicio de la Zybo pierde los eventos que todavía están en su RAM y una desconexión prolongada puede llenar las colas. La maqueta mantiene control local ante la caída de la red.

## 5. Reproducción y archivos de entrega

1. **Vivado.** Abrir [gasguard.xpr](fpga/vivado/gasguard.xpr) para la variante con servo, reconstruir con [build.tcl](fpga/scripts/build.tcl) o usar el bitstream suministrado. Seleccionar la variante de mando digital para el driver de la electroválvula o la de PWM para el servo.
2. **Vitis.** Crear la plataforma `standalone` para `ps7_cortexa9_0` con el XSA de esa variante y compilar las [fuentes C](fpga/vitis/src). Programar la PL, inicializar el PS desde la plataforma y ejecutar el ELF por JTAG. Revisar la UART a 115200 baudios. [Guía de construcción y ejecución](docs/PUESTA_EN_MARCHA.md)

El firmware de la ESP32 y el monitor completo están en el primer commit. Para reproducir la telemetría y los avisos, seguir la guía de esa versión. [Fuentes de la integración completa](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/tree/f3a29da1095f7c12396c51d733e52848a71bbb58) · [Guía de ESP32 y web](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/blob/f3a29da1095f7c12396c51d733e52848a71bbb58/docs/PUESTA_EN_MARCHA.md#4-publicar-la-aplicación-en-vercel)

| Ruta | Contenido |
| --- | --- |
| [fpga/vivado](fpga/vivado) | Proyecto `gasguard.xpr`, diseño de bloques del servo y su archivo Verilog de nivel superior. |
| [fpga/src](fpga/src), [fpga/constraints](fpga/constraints) y [fpga/scripts](fpga/scripts) | Block Design, Verilog, restricciones y scripts de construcción. |
| [fpga/vitis/src](fpga/vitis/src) | Fuentes y cabeceras para la aplicación ARM. Vitis genera la configuración de compilación y enlace desde su plantilla. |
| [entrega](entrega) | [Bitstream](entrega/gasguard_digital.bit) y [XSA de mando digital](entrega/gasguard_digital.xsa), [bitstream](entrega/servo/gasguard.bit) y [XSA del servo](entrega/servo/gasguard.xsa), [ELF común](entrega/gasguard.elf), [sumas SHA-256](entrega/SHA256.json) y presentación. |
| [evidencias](evidencias) | Diagrama de Vivado, video del proyecto y enlaces a los registros de pruebas. |

## 6. Conclusiones

- El Cortex-A9 ejecutó la lógica del detector sobre la Zybo y utilizó la PL para leer entradas, medir el tiempo y aplicar las órdenes de salida. La sesión de banco registró la habilitación y el corte con movimiento del servo.
- El temporizador permitió verificar los plazos de la FSM con una base de tiempo común. El PIR introduce una espera condicionada y el rearme físico conserva el cierre hasta que se cumplan las condiciones programadas.
- La separación del control local y la comunicación permitió comprobar el actuador con la ESP32 pausada y validar de forma independiente el intercambio I²C y la distribución de eventos. La recepción en el teléfono se verifica con una prueba de extremo a extremo.

## Referencias

- [Guía de evaluación · Electrónica Digital II 2026-2](https://github.com/jovelasquezs/2026-2_Lab_Electronica_Digital_2_G3yG4/blob/main/labs/proyecto_final/README.md)
- [Digilent · Manual Zybo Z7](https://digilent.com/reference/_media/reference/programmable-logic/zybo-z7/zybo-z7_rm.pdf)
- [AMD · Zynq-7000 Technical Reference Manual, UG585](https://docs.amd.com/r/en-US/ug585-zynq-7000-SoC-TRM)
- [MicroPython · Interfaz `machine.I2C`](https://docs.micropython.org/en/v1.29.0/library/machine.I2C.html)
