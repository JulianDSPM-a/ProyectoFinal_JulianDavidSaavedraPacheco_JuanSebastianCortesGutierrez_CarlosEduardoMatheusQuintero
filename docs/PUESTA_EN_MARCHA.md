# Puesta en marcha

**Carga el ELF y los archivos MicroPython actualizados juntos.** El WROOM inicia las consultas por I²C y la Zybo responde en `0x42`. Puedes reutilizar el bitstream y el XSA de la entrega, que exponen el mismo periférico I²C1 en JC1 y JC2.

## 1. Cableado I²C

Apagar ambas placas antes de conectar. Usar señales de 3,3 V, cables cortos y tierra común.

| Zybo Z7-10 | FPGA | ESP32 DevKit/WROOM | Función |
| --- | --- | --- | --- |
| JC1 | V15 | GPIO22 | SCL |
| JC2 | W15 | GPIO21 | SDA |
| JC5 o JC11 | GND | GND | Referencia común |

Añadir una resistencia de **4,7 kΩ de SCL a 3,3 V** y otra de **4,7 kΩ de SDA a 3,3 V**. Alimentar la ESP32 por su USB. No unir dos salidas de alimentación ni poner pull-ups a 5 V. La OLED continúa en I²C0. La Zybo usa I²C1 como dispositivo de 7 bits en **0x42** y la ESP32 genera SCL a **100 kHz**. Los pines se contrastaron con el [XDC oficial de Digilent](https://github.com/Digilent/digilent-xdc/blob/master/Zybo-Z7-Master.xdc).

El transistor/driver de la electroválvula y el acondicionamiento del MQ-2 siguen siendo los del montaje original. No conectar una bobina directamente a un GPIO.

### Variante con servo posicional SG90 o MG90S

Esta variante mueve una válvula de maqueta. Un servo de hobby puede quedarse en la última posición si pierde alimentación. Usa el montaje de prueba sin gas ni presión.

Con las placas y la fuente apagadas, retira de **JE4** el cable que va al driver de la electroválvula. Confirma el orden de los cables de tu servo antes de conectar.

| Cable usual del servo | Conexión |
| --- | --- |
| Naranja o amarillo, señal | Pmod **JE4** de la Zybo, pin FPGA **H15**, señal PWM de 3,3 V |
| Marrón o negro, GND | Negativo de la fuente del servo y **JE5** o **JE11** de la Zybo |
| Rojo, alimentación | Positivo de una fuente regulada externa, de 4,8 V nominales o 5 V si lo admite el modelo |

El positivo de la fuente del servo va únicamente al servo. Dimensiona la fuente para la corriente de arranque y bloqueo del servomotor. [Manual de la Zybo Z7](https://digilent.com/reference/_media/reference/programmable-logic/zybo-z7/zybo-z7_rm.pdf), [TowerPro SG90](https://towerpro.com.tw/product/sg90-analog/), [TowerPro MG90S](https://towerpro.com.tw/product/mg90s-3/).

Con la unidad corta de la sección de Vivado, compila la variante con este comando:

```powershell
& 'C:\AMDDesignTools\2025.2\Vivado\bin\vivado.bat' -mode batch -source G:/fpga/scripts/build.tcl -tclargs --servo
```

El proyecto se genera en `fpga/build_servo`. En la configuración de ejecución de Vitis, selecciona el bitstream **detector_servo.bit** de la subcarpeta `servo` de la entrega y usa el **detector_hibrido.elf** actual. Si creas una plataforma de Vitis para la variante, selecciona **detector_servo.xsa**. Mantén activados el reinicio del sistema, la programación del dispositivo y la inicialización del PS al arrancar.

Prueba primero con el brazo del servo libre. Al iniciar, JE4 ordena cierre con **1,0 ms**. Después de 5 s continuos sin gas, una nueva pulsación de **BTN4** ordena apertura con **2,0 ms**. Marca la posición del eje al abrir, apaga la fuente del servo y monta el brazo apuntando verticalmente hacia abajo. Enciende la fuente y simula una detección en el banco después de abrir. Comprueba que el brazo quede horizontal al cerrar, a 90° de la posición de apertura. El ángulo real depende de la unidad y del montaje. Si hace falta corregir el ángulo, ajusta los pulsos en `fpga/src/servo_valvula.v` en pasos pequeños, dentro del rango admitido por el servo. Recompila y comprueba el recorrido sin forzar los topes.

## 2. Vivado 2025.2

Usar una ruta corta en Windows. Desde PowerShell, en la carpeta raíz del proyecto:

```powershell
subst G: "$((Get-Location).Path)"
& 'C:\AMDDesignTools\2025.2\Vivado\bin\vivado.bat' -mode batch -source G:/fpga/scripts/build.tcl -nojournal -log G:/tmp/vivado-build.log
```

Si G: ya apunta a esta carpeta, no volver a asignarla. Si otra unidad ocupa G:, elegir una libre y adaptar los comandos. El script crea `fpga/build/detector_notificaciones.xpr`, valida el Block Design, sintetiza, implementa, genera el `.bit` y exporta `fpga/build/detector_notificaciones.xsa` con bitstream.

El script abre la copia del Block Design original, habilita **ZYNQ7 Processing System → Peripheral I/O Pins → I2C1 → EMIO**, hace externa su interfaz, la llama `esp32_iic` y añade los constraints de JC1/JC2. Los buffers bidireccionales IOBUF los genera el wrapper de Vivado. No se implementa I²C por software ni en Verilog.

Para verlo en la interfaz gráfica, abrir el `.xpr` generado y luego `Sistema_gas`. `temporizador_ms_0` sigue conectado a FCLK_CLK0 de 50 MHz y `axi_gpio_tiempo`; no reemplazarlo por un temporizador de la ESP32.

## 3. Vitis 2025.2

Opción automática, con el XSA ya generado:

```powershell
& 'C:\AMDDesignTools\2025.2\Vitis\bin\vitis.bat' -s G:/fpga/scripts/build_vitis.py
```

El script crea un workspace aparte en `fpga/build/vitis`, una plataforma para `ps7_cortexa9_0`, dominio `standalone`, e importa todos los `.c/.h` de `fpga/vitis/src` a la aplicación `detector_hibrido`.

Opción gráfica:

1. Abrir un workspace nuevo o una copia del workspace recibido.
2. Crear una Platform Component con el **nuevo** `detector_notificaciones.xsa`, `ps7_cortexa9_0`, `standalone`. Compilarla.
3. Crear Application Component `detector_hibrido`, plantilla `Empty Application`, con esa plataforma.
4. Importar **todos** los archivos `.c` y `.h` de `fpga/vitis/src`. El CMake de la plantilla recoge las fuentes. No mezclar con otro `main.c`.
5. Compilar. `xparameters.h` debe contener los controladores I²C0 e I²C1, GPIO gas, GPIO tiempo y XADC. No editar manualmente las direcciones para ocultar una plataforma desactualizada.
6. Programar el bitstream nuevo y ejecutar el ELF de la aplicación, con la inicialización PS del **mismo XSA**. Ver la UART a 115200 baudios.

El `main.c` integrado añade inicialización de notificaciones y dos llamadas por vuelta. El control y la escritura de actuadores siguen antes de las comunicaciones. El rearme continúa siendo **BTN4/MIO50**, con las condiciones originales de ausencia de gas; la web no abre la válvula.

## 4. Publicar la aplicación en Vercel

El monitor del proyecto está disponible en [GasGuard](https://gasguard-xi.vercel.app/). Para reproducir el despliegue en otra cuenta, iniciar sesión en esa cuenta y seguir estos pasos.

1. En Vercel, crear un proyecto para la carpeta `web` (si se importa un repositorio, **Root Directory = web**). Framework: Vite. Build: `npm run build`. Output: `dist`. Node.js 22 o una versión compatible posterior.
2. Crear una base **Upstash Redis** desde Marketplace/Storage y conectarla a ese proyecto. Si Vercel agrega `KV_REST_API_URL` y `KV_REST_API_TOKEN` en Production, GasGuard las usa directamente. Para una base externa, usar las dos variables `UPSTASH_REDIS_REST_*` de la tabla. [Upstash Redis en Vercel Marketplace](https://vercel.com/marketplace/upstash/upstash-kv).
3. Si `web/.env.local` aún no existe, ejecutar `npm ci` y `npm run keys` desde `web` para generar las claves de acceso y VAPID. Editar el archivo local, sustituir `VAPID_SUBJECT` por el correo con prefijo `mailto:` y completar la configuración de Redis.
4. En Project Settings → Environment Variables, añadir las siguientes variables para **Production**. Los secretos nunca llevan prefijo `VITE_`.

| Variable | Valor |
| --- | --- |
| `DEVICE_ID` | `zybo-gas-01` |
| `DEVICE_TOKEN` | Clave generada; solo ESP32 y servidor |
| `DASHBOARD_TOKEN` | Clave generada para el responsable |
| `CONTACT_TOKEN` | Clave generada que compartirás con personas de apoyo |
| `VAPID_PUBLIC_KEY` | Clave pública generada |
| `VAPID_PRIVATE_KEY` | Clave privada generada; solo servidor |
| `VAPID_SUBJECT` | `mailto:tu-correo-real` |
| `UPSTASH_REDIS_REST_URL` | URL HTTPS REST de Upstash si conectas la base manualmente |
| `UPSTASH_REDIS_REST_TOKEN` | Token REST de escritura si conectas la base manualmente |

5. Desplegar o hacer **Redeploy** después de guardar variables. El frontend y `/api/*` deben compartir dominio. `vercel.json` dirige las rutas API a una única función Node.js.
6. Usar el dominio de **producción**, accesible por HTTPS sin una pantalla de inicio de sesión de Vercel. Si tu configuración protege producción, necesitarás un dominio/acceso que permita a la ESP32 llamar la API; la aplicación ya exige su propia clave por petición.
7. Abrir `https://TU-DOMINIO/api/config`: debe responder JSON con `configured: true`, una clave VAPID pública y el identificador. Nunca expone claves privadas.

Alternativa por CLI, desde `web`:

```powershell
vercel login
vercel link
vercel env add DEVICE_TOKEN production
# Repetir env add para las demás variables; pegar el valor en el prompt.
vercel --prod
```

No pegar secretos en comandos que queden en el historial. Usar los prompts de Vercel o su formulario. Si se cambia el par VAPID, eliminar y volver a crear las suscripciones de cada navegador.

## 5. Programar la ESP32 con MicroPython

### Prueba de red con el ESP32 clásico, sin Zybo

1. Conectar el DevKit por USB de datos y elegir el puerto detectado en Thonny → Herramientas → Opciones → Intérprete → MicroPython (ESP32). Si la placa ya responde con MicroPython compatible, usar el firmware instalado. Si necesitas instalarlo y puedes reemplazar lo que tiene la placa, seleccionar la imagen **ESP32_GENERIC** de [MicroPython oficial](https://micropython.org/download/ESP32_GENERIC/).
2. Completar `WIFI_SSID` y `WIFI_PASSWORD` en el `config.py` local. `API_HOST` es `gasguard-xi.vercel.app`. Usar el `DEVICE_TOKEN` de la aplicación y el `ca.pem` de ese dominio.
3. Copiar al directorio raíz del dispositivo `config.py`, `ca.pem`, `https_client.py`, `i2c_link.py`, `protocol.py` y `diagnostico.py`. En la consola de Thonny, ejecutar:

```python
import diagnostico
diagnostico.run()
```

Se espera `Controlador I2C disponible: True` y `DEVICE_TOKEN: reconocido. Wi-Fi, hora y TLS listos.` El diagnóstico usa peticiones GET y no emite avisos. Puedes esperar a tener la Zybo antes de añadir `main.py`.

### Firmware completo para el WROOM

1. Usar [MicroPython ESP32_GENERIC](https://micropython.org/download/ESP32_GENERIC/) para el DevKit/WROOM. El enlace usa el periférico `machine.I2C`. Puedes confirmar que aparece antes de copiar `main.py`:

```python
import machine, sys
print(sys.implementation)
print(hasattr(machine, 'I2C'))
```

2. Completar `config.py` con SSID, contraseña, `API_HOST` (dominio sin `https://`) y el `DEVICE_TOKEN` de Vercel. El WROOM usa SCL en GPIO22 y SDA en GPIO21.
3. Usar el `ca.pem` preparado para producción. Si necesitas renovarlo, ejecutar desde la raíz:

```powershell
.\tools\export_ca.ps1 -ServerName 'gasguard-xi.vercel.app'
```

El script valida el certificado y nombre del servidor mediante Windows antes de guardar `firmware/esp32/ca.pem`. No acepta certificados inválidos. Si el proveedor cambia de cadena de certificados, actualizar la CA. El cliente usa `CERT_REQUIRED` y SNI; no desactivar esa validación.

4. Con Thonny, guardar en la raíz de la ESP32 `i2c_link.py`, `protocol.py`, `journal.py`, `https_client.py`, `config.py`, `ca.pem` y, al final, `main.py`.
5. Reiniciar. La consola debe mostrar `GasGuard: ESP32 consulta a la Zybo en I2C 0x42`. La ESP32 sincroniza la hora con NTP, guarda cada evento antes de confirmarlo por I²C y reintenta los envíos si falla la conexión.
6. Cuando tengas la Zybo, programar el bitstream y ejecutar el ELF actualizado. La UART de la Zybo muestra `I2C1 destino 0x42. La ESP32 inicia las consultas.` En la web debe aparecer una lectura reciente y el evento de inicio. Si la ESP32 repite un error I²C, comprobar GND, los pines y las dos resistencias antes de probar una fuga simulada.

Los archivos `events0.json` y `events1.json` los crea automáticamente la cola persistente. No borrarlos durante una desconexión si hay avisos pendientes.

## 6. Activar las notificaciones web

1. Abrir la URL de producción HTTPS en el teléfono o computador.
2. Pulsar **Conectar detector** e ingresar `DASHBOARD_TOKEN` en tu dispositivo. Un contacto de apoyo ingresa `CONTACT_TOKEN`.
3. En **Contactos** o **Monitor**, escribir un nombre y pulsar **Activar notificaciones**. Aceptar el permiso del navegador.
4. Pulsar **Enviar prueba** y comprobar físicamente que aparece el aviso. La respuesta del servidor solo confirma aceptación del proveedor push, no que se leyó.
5. Repetir en cada contacto. Responsable: todos los avisos. Apoyo: solo código 3, gas persistente tras el cierre.

En **iPhone/iPad con iOS 16.4 o posterior**, añadir primero la web a la pantalla de inicio, abrirla desde ese icono y activar notificaciones allí. Es el flujo documentado por [WebKit](https://webkit.org/blog/13878/web-push-for-web-apps-on-ios-and-ipados/). En Android usar un navegador con Web Push y permitir avisos a nivel de sitio y sistema operativo. Modo No molestar, cierre forzado del navegador y falta de Internet pueden retrasar o impedir avisos.

No se envían SMS a líneas oficiales ni a números personales. Los contactos deben registrar su navegador. La opción **Desactivar** elimina la suscripción de ese navegador; cerrar sesión no elimina una suscripción existente.

## 7. Demostración

Con ambas placas conectadas y el ELF nuevo en ejecución, puedes comprobar primero I²C desde el REPL de la ESP32. Si `main.py` ya está corriendo, interrúmpelo con `Ctrl+C` antes de ejecutar:

```python
import diagnostico
diagnostico.run_i2c()
```

El resultado `I2C OK` significa que llegó una trama de telemetría completa y pasó su CRC. Después reinicia la ESP32 con `main.py` instalado y abre GasGuard en modo conectado.

El selector de escenarios de la web utiliza datos de ejemplo y no transmite eventos al servidor. Para probar la cadena real, seguir la tabla de pruebas de banco en `VALIDACION.md`. Usar entradas simuladas, sin liberar gas.

Al finalizar, verificar que la OLED, buzzer, botón y válvula siguen comportándose igual que en el programa de los compañeros, incluso con la ESP32 desconectada.
