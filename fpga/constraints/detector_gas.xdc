# Entradas digitales
# JE2 - MQ-2: salida digital DO
set_property -dict {PACKAGE_PIN W16 IOSTANDARD LVCMOS33} [get_ports {entradas_mq2_pir_tri_i[0]}]

# JE3 - PIR: deteccion de movimiento
set_property -dict {PACKAGE_PIN J15 IOSTANDARD LVCMOS33} [get_ports {entradas_mq2_pir_tri_i[1]}]

# Salidas digitales
# JE1 - Buzzer: mando del transistor
set_property -dict {PACKAGE_PIN V12 IOSTANDARD LVCMOS33} [get_ports {salidas_buzzer_valvula_tri_o[0]}]

# JE4 - Mando del transistor en la versión original o señal PWM en la variante servo
set_property -dict {PACKAGE_PIN H15 IOSTANDARD LVCMOS33} [get_ports {salidas_buzzer_valvula_tri_o[1]}]

# JA1: nodo intermedio del divisor del MQ-2, VAUX14 positivo
set_property -dict {PACKAGE_PIN N15 IOSTANDARD LVCMOS33} [get_ports {gas_adc_v_p}]

# JA7: referencia del canal analogico, conectada a GND, VAUX14 negativo
set_property -dict {PACKAGE_PIN N16 IOSTANDARD LVCMOS33} [get_ports {gas_adc_v_n}]

