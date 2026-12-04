# Vivado 2025.2. Rebuild the supplied design, retaining its original IP and timer.
set root [file normalize [file join [file dirname [info script]] ..]]
set servo [expr {[lsearch -exact $argv --servo] >= 0}]
set out [file join $root [expr {$servo ? "build_servo" : "build"}]]
set nombre [expr {$servo ? "detector_servo" : "detector_notificaciones"}]
create_project -force $nombre $out -part xc7z010clg400-1
set_property target_language Verilog [current_project]
add_files [list [file join $root src temporizador_ms.v]]
if {$servo} {
    add_files [list [file join $root src servo_valvula.v]]
}
import_files [list [file join $root src Sistema_gas.bd]]
open_bd_design [get_files Sistema_gas.bd]
set ps [get_bd_cells processing_system7_0]
# I2C0 (OLED on MIO) is preserved. I2C1 uses the Zynq hardware controller via EMIO.
set_property -dict [list CONFIG.PCW_I2C1_PERIPHERAL_ENABLE {1} CONFIG.PCW_I2C1_I2C1_IO {EMIO}] $ps
make_bd_intf_pins_external [get_bd_intf_pins processing_system7_0/IIC_1]
set_property name esp32_iic [get_bd_intf_ports IIC_1_0]
if {$servo} {
    # JE1 conserva el buzzer. JE4 recibe PWM a partir del bit de apertura del AXI GPIO.
    delete_bd_objs [get_bd_intf_ports salidas_buzzer_valvula]
    set driver [create_bd_cell -type module -reference servo_valvula servo_valvula_0]
    set salida [create_bd_port -dir O -from 1 -to 0 salidas_buzzer_valvula_tri_o]
    connect_bd_net [get_bd_pins axi_gpio_gas/gpio2_io_o] [get_bd_pins $driver/mandos]
    connect_bd_net [get_bd_pins $driver/salidas] $salida
    connect_bd_net [get_bd_pins processing_system7_0/FCLK_CLK0] [get_bd_pins $driver/clk]
    connect_bd_net [get_bd_pins rst_ps7_0_50M/peripheral_aresetn] [get_bd_pins $driver/resetn]
}
validate_bd_design
save_bd_design
generate_target all [get_files Sistema_gas.bd]
set wrapper [make_wrapper -files [get_files Sistema_gas.bd] -top]
add_files -norecurse $wrapper
add_files -fileset constrs_1 [glob [file join $root constraints *.xdc]]
set_property top Sistema_gas_wrapper [current_fileset]
update_compile_order -fileset sources_1
write_bd_tcl -force [file join $out sistema_gas_integrado.tcl]
if {[lsearch -exact $argv --validate-only] < 0} {
    launch_runs impl_1 -to_step write_bitstream -jobs 4
    wait_on_run impl_1
    if {[get_property PROGRESS [get_runs impl_1]] ne "100%"} {error "Implementation failed"}
    open_run impl_1
    report_timing_summary -file [file join $out timing.rpt]
    report_drc -file [file join $out drc.rpt]
    write_hw_platform -fixed -include_bit -force -file [file join $out ${nombre}.xsa]
}
