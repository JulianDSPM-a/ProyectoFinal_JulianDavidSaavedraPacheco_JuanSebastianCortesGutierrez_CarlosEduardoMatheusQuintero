set root [file normalize [file join [file dirname [info script]] .. ..]]
cd [file join $root tmp]
exec xvlog [file join $root fpga src temporizador_ms.v] [file join $root tests tb_temporizador.v]
exec xelab tb_temporizador -s timer_test -timescale 1ns/1ps
puts [exec xsim timer_test -runall]
