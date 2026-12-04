# Zybo Z7-10: JC1 / JC2 (Digilent master XDC).
set_property -dict {PACKAGE_PIN V15 IOSTANDARD LVCMOS33} [get_ports esp32_iic_scl_io]
set_property -dict {PACKAGE_PIN W15 IOSTANDARD LVCMOS33} [get_ports esp32_iic_sda_io]
# External pull-ups 4.7 kohm to 3.3 V are required on both lines.
