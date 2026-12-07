# Vivado 2025.2. Rebuild the supplied design, retaining its original IP and timer.
set root [file normalize [file join [file dirname [info script]] ..]]
set servo [expr {[lsearch -exact $argv --servo] >= 0}]
set out [file join $root [expr {$servo ? "build_servo" : "build"}]]
set nombre [expr {$servo ? "gasguard" : "gasguard_digital"}]
create_project -force $nombre $out -part xc7z010clg400-1
set_property target_language Verilog [current_project]
add_files [list [file join $root src temporizador_ms.v]]
if {$servo} {
    add_files [list [file join $root src servo_valvula.v]]
    set design [file join $root vivado Sistema_gas.bd]
} else {
    set design [file join $root src Sistema_gas.bd]
}
import_files [list $design]
open_bd_design [get_files Sistema_gas.bd]
if {!$servo} {
    set ps [get_bd_cells processing_system7_0]
    # I2C0 conserva la OLED. I2C1 se expone hacia la ESP32 por EMIO.
    set_property -dict [list CONFIG.PCW_I2C1_PERIPHERAL_ENABLE {1} CONFIG.PCW_I2C1_I2C1_IO {EMIO}] $ps
    make_bd_intf_pins_external [get_bd_intf_pins processing_system7_0/IIC_1]
    set_property name esp32_iic [get_bd_intf_ports IIC_1_0]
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
