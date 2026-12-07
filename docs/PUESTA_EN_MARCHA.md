# Ejecutar GasGuard en la Zybo Z7-10

Usar **Vivado y Vitis 2025.2** con soporte para Zynq-7000. La aplicación se ejecuta en el Cortex-A9 0 de la Zybo y realiza el control local de forma autónoma. La ESP32 y el monitor web se usan para telemetría y avisos remotos. Sus fuentes y su configuración están en la [versión completa del proyecto](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/tree/f3a29da1095f7c12396c51d733e52848a71bbb58).

## 1. Seleccionar la variante y conectar la maqueta

| Actuador conectado a JE4 | XSA para la plataforma de Vitis | Bitstream para la PL |
| --- | --- | --- |
| Servo posicional de la maqueta | [gasguard.xsa](../entrega/servo/gasguard.xsa) | [gasguard.bit](../entrega/servo/gasguard.bit) |
| Etapa de mando de electroválvula | [gasguard_digital.xsa](../entrega/gasguard_digital.xsa) | [gasguard_digital.bit](../entrega/gasguard_digital.bit) |

El [ELF de entrega](../entrega/gasguard.elf) sirve para las dos configuraciones suministradas. Cada XSA contiene el bitstream de su variante.

| Señal | Conexión |
| --- | --- |
| Buzzer | JE1, a través de su etapa de mando |
| MQ-2 digital | JE2, DO activo en bajo con señal compatible con 3,3 V |
| PIR | JE3, salida digital con señal compatible con 3,3 V |
| Servo o etapa de mando | JE4 y tierra común. El servo usa alimentación externa acorde a su modelo. |
| MQ-2 analógica | JA1 y JA7, canal VAUX14. Mantener el divisor y la referencia a tierra del montaje. |
| OLED | I²C0 en MIO10/11, dirección de 7 bits `0x3C` |
| Rearme | BTN4 de la Zybo, MIO50 |

Conectar con la alimentación apagada. La bobina requiere su etapa de potencia. Para comprobar la maqueta, simular la señal de detección en el banco, sin gas combustible ni presión. [Restricciones de pines](../fpga/constraints/detector_gas.xdc)

## 2. Vivado 2025.2

Usa una unidad corta para ambos programas. Vitis genera rutas profundas al construir el BSP y en Windows puede superar el límite de longitud. Desde la raíz del repositorio, con la letra `G:` libre, ejecuta:

```powershell
subst G: "$((Get-Location).Path)"
Set-Location G:/
```

Para abrir el proyecto del servo, en Vivado selecciona **File → Open Project** y abre [gasguard.xpr](../fpga/vivado/gasguard.xpr) desde la unidad corta. El proyecto incluye el diseño de bloques y el Verilog de nivel superior, y enlaza el resto de las fuentes mediante rutas relativas. Puedes generar el bitstream con **Generate Bitstream** o utilizar los binarios suministrados y continuar con Vitis.

Para reconstruir desde la terminal, ejecuta lo siguiente en la unidad corta. Ajusta la ubicación de Vivado si lo instalaste en otra carpeta.

```powershell
$vivado = 'C:/AMDDesignTools/2025.2/Vivado/bin/vivado.bat'
# Variante de la maqueta con servo
& $vivado -mode batch -source G:/fpga/scripts/build.tcl -tclargs --servo
```

El comando genera `fpga/build_servo/gasguard.xpr` y `fpga/build_servo/gasguard.xsa`. Para el mando digital, ejecuta el mismo comando sin `-tclargs --servo`. En ese caso quedan `fpga/build/gasguard_digital.xpr` y `fpga/build/gasguard_digital.xsa`. En ambos casos, el `.bit` queda en `impl_1`, dentro de la carpeta `.runs` del proyecto generado.

Abre el `.xpr` y luego el diagrama `Sistema_gas` para inspeccionarlo. El script [build.tcl](../fpga/scripts/build.tcl) usa el mismo diseño de bloques del proyecto con servo, reúne los archivos Verilog y XDC, y exporta el hardware para Vitis.

## 3. Vitis 2025.2

### Crear el proyecto y compilar por script

Desde la unidad corta de la sección anterior, ejecuta:

```powershell
$env:GASGUARD_VARIANT = 'servo'  # o 'digital' para la electroválvula
$vitis = 'C:/AMDDesignTools/2025.2/Vitis/bin/vitis.bat'
& $vitis -s G:/fpga/scripts/build_vitis.py
```

El script usa primero el XSA reconstruido de la variante seleccionada, si existe. En una copia nueva, usa el XSA suministrado en `entrega/`. Vitis genera la plataforma, el dominio `standalone_ps7_cortexa9_0` y la aplicación `gasguard`. El espacio de trabajo queda en `fpga/build_servo/vitis` o `fpga/build/vitis`. El comando imprime la ruta al ELF generado.

### Crear el proyecto en la interfaz de Vitis

1. Crea un espacio de trabajo en una ruta corta. En **File → New Component → Platform**, selecciona el XSA de la variante. Usa el procesador `ps7_cortexa9_0` y el sistema `standalone`. Compila la plataforma.
2. Crea el componente **Application** con esa plataforma y el dominio `standalone`. Selecciona **Empty Application** e importa todos los archivos `.c` y `.h` de [fpga/vitis/src](../fpga/vitis/src). Compila la aplicación. Vitis genera los archivos CMake y el script de enlace a partir de la plataforma y su plantilla.

### Programar y ejecutar por JTAG

1. Conecta el puerto USB-JTAG de la Zybo y enciende la placa.
2. En Vitis, ejecuta el componente en hardware con **Run**. En la configuración de lanzamiento selecciona el ELF, habilita el reinicio del sistema, la programación de la FPGA y la inicialización del PS. Usa el bitstream y la inicialización de la misma plataforma XSA. Para cargar el ELF suministrado, selecciónalo en lugar del compilado en el componente.
3. Abre la UART USB a **115200, 8N1**. El arranque muestra `ESPERA HABILITACION`. Tras cinco segundos continuos sin detección, pulsa BTN4 para pasar a `VIGILANCIA`. Comprueba la OLED y el actuador, y reproduce en banco un cambio en la entrada de detección. La [evidencia UART](https://github.com/JulianDSPM-a/ProyectoFinal_JulianDavidSaavedraPacheco_JuanSebastianCortesGutierrez_CarlosEduardoMatheusQuintero/blob/f3a29da1095f7c12396c51d733e52848a71bbb58/evidencias/banco/uart-zybo-servo.txt) registra un ejemplo.
